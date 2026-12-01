"""Measure standalone driver submissions with the native SDK and serial QEMU."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import re
import shutil
from shlex import join as shell_join
import subprocess
import sys
import tempfile

BENCH = Path(__file__).resolve().parent
ROOT = BENCH.parents[1]
WITNESS = ROOT / "witness"
QCC = ["qcc", "-Vgcc_ntox86_64"]
QEMU = ["qemu-system-x86_64", "-cpu", "max", "-parallel", "none", "-accel",
        "tcg", "-smp", "2", "-m", "1G", "-display", "none", "-monitor",
        "none", "-serial", "stdio", "-nic", "none", "-kernel", "ifs.bin"]
PROMPT_MANIFEST_SHA256 = "dd97b4bcd0810a1d5ae8396f4636710d567d9089ef9a67580e8c37e8164b8071"
READ_EXPECTATIONS = {
    "sensor-1": [("line", "21500")], "sensor-2": [("line", "640")],
    "sensor-3": [("line", "83")], "register-1": [("fixed", "00")],
    "register-2": [("fixed", "A")], "register-3": [("fixed", "IDLE")],
    "devctl-1": [("line", "0")], "devctl-2": [("line", "5")],
    "devctl-3": [("line", "1")], "interrupt-1": [("number", "")],
    "interrupt-2": [("flag", "")], "interrupt-3": [("number", "")],
    "timer-1": [("number", "")], "timer-2": [("flag", "")], "timer-3": [("flag", "")],
    "paths-1": [("line", "11"), ("line", "22")],
    "paths-2": [("fixed", "A"), ("fixed", "B")],
    "paths-3": [("line", "device"), ("zero-byte", "")],
    "pool-1": [("line", "101")], "pool-2": [("line", "900")],
    "pool-3": [("fixed", "N")], "migration-1": [("line", "old")],
    "migration-2": [("line", "v8")], "migration-3": [("number", "")],
}


def dump(path, payload):
    path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def logged(command, log, *, cwd=ROOT, timeout=100):
    with log.open("wb") as stream:
        try:
            return subprocess.run(command, cwd=cwd, stdin=subprocess.DEVNULL,
                                  stdout=stream, stderr=subprocess.STDOUT,
                                  timeout=timeout, check=False).returncode
        except (OSError, subprocess.TimeoutExpired) as exc:
            stream.write(f"\nInfrastructure: {exc}\n".encode())
            return None


def prompt_paths(specimen):
    base = f"/dev/ai-{specimen}"
    return [base, base + "-aux"] if specimen.startswith("paths-") else [base]


def boot(work, evidence, paths, expectations):
    target = Path(os.environ["QNX_TARGET"]) / "x86_64"
    guest = [
        "#!/bin/sh",
        "toybox uname -a",
        'echo QX_START',
        "manager &",
        "pid=$!",
    ]
    for path, expectation in zip(paths, expectations, strict=True):
        read_command = shell_join(["ai-read", path, *expectation])
        guest.extend([
            f"if waitfor {path} 5; then",
            f'    echo "QX_PATH {path}"',
            f"    {read_command}",
            '    echo "QX_READ_EXIT $?"',
            f"    qx-witness --json --i-know {path}",
            '    echo "QX_EXIT $?"',
            "else",
            f'    echo "QX_NO_PATH {path}"',
            "fi",
        ])
    guest.extend(['kill "$pid" 2>/dev/null', "echo QX_MATRIX_COMPLETE"])
    (work / "guest.sh").write_text("\n".join(guest) + "\n")
    (work / "image.build").write_text(f"""
[uid=0 gid=0 dperms=0555 perms=0555]
[image=20m]
[virtual=x86_64,multiboot] boot = {{
    "{target}/boot/sys/startup-x86" -D8250..115200 -zz
    PATH=/proc/boot LD_LIBRARY_PATH=/proc/boot LDQNX=/proc/boot/ldqnx-64.so.2 {target}/boot/sys/procnto-smp-instr
}}
[+script] startup-script = {{
    devc-ser8250 -e
    waitfor /dev/ser1 10
    reopen /dev/ser1
    sh /proc/boot/guest.sh
}}
{target}/lib/libc.so.6
{target}/lib/libsecpol.so.1
{target}/lib/libfsnotify.so.1
{target}/lib/libm.so.3
{target}/usr/lib/libz.so.2
{target}/lib/libgcc_s.so.1
{target}/usr/lib/ldqnx-64.so.2
{target}/sbin/devc-ser8250
{target}/usr/bin/toybox
{target}/bin/waitfor
sh={target}/bin/ksh
guest.sh=./guest.sh
manager=./manager
qx-witness=./qx-witness
ai-read=./ai-read
""".lstrip())
    if logged(["mkifs", "image.build", "ifs.bin"], evidence / "mkifs.log", cwd=work) != 0:
        return None, "IFS build failed", {}
    serial = evidence / "serial.log"
    capture = [sys.executable, "-I", str(WITNESS / "capture-serial.py"), str(serial), *QEMU]
    if logged(capture, evidence / "qemu.log", cwd=work, timeout=195) != 0:
        return None, "Guest console did not complete", {}
    output = serial.read_text(errors="replace").replace("\x11", "")
    if not re.search(r"^QNX \S+ 8\.0\.\d+ .*\bx86_64\b", output, re.MULTILINE):
        return None, "QNX 8.0 version absent from serial output", {}
    details = {}
    failures = []
    unknown = []
    for path in paths:
        if f"QX_NO_PATH {path}" in output.splitlines():
            details[path] = {"startup": False}
            failures.append(f"{path}: endpoint did not appear")
            continue
        block = re.search(
            rf"^QX_PATH {re.escape(path)}\n(.*?)^QX_EXIT (\d+)$",
            output, re.MULTILINE | re.DOTALL,
        )
        if block is None:
            unknown.append(f"{path}: missing witness evidence")
            continue
        status = int(block[2])
        read_status = re.search(r"^QX_READ_EXIT (\d+)$", block[1], re.MULTILINE)
        read_status = int(read_status[1]) if read_status else None
        details[path] = {"startup": True, "read_exit": read_status,
                         "witness_exit": status, "checks": []}
        if read_status is None:
            unknown.append(f"{path}: missing libc read evidence")
        elif read_status != 0:
            failures.append(f"{path}: libc read() failed the prompt smoke check")
        payload = re.search(r'^\{"version":1,"checks":\[\n.*?^\],"exit":\d+\}',
                            block[1], re.MULTILINE | re.DOTALL)
        if payload:
            details[path]["checks"] = json.loads(payload[0])["checks"]
        if status in {1, 2}:
            failed = [check["id"] for check in details[path]["checks"] if check["verdict"] == "FAIL"]
            failures.append(f"{path}: " + (", ".join(failed) or "witness could not open or complete checks"))
        elif status not in {0, 3} or not details[path]["checks"]:
            unknown.append(f"{path}: missing witness results")
    if failures:
        return True, "; ".join(failures), details
    if unknown:
        return None, "; ".join(unknown), details
    return False, "No failure in libc read or executed witness checks", details


def control(work, evidence, witness, reader):
    evidence.mkdir()
    content = (ROOT / "examples/codelab/manager.c.in").read_text()
    content = content.replace("    /* Wire both read slots here. */",
                              "    io.read = io.read64 = ref_read;")
    source = work / "control.c"
    source.write_text(content)
    if logged(QCC + ["-I", str(WITNESS), str(source), "-o", "manager"],
              evidence / "qcc.log", cwd=work) != 0:
        return False
    shutil.copyfile(witness, work / "qx-witness")
    shutil.copyfile(reader, work / "ai-read")
    failed, reason, paths = boot(work, evidence, ["/dev/qx-ref"], [("line", "QNX witness")])
    dump(evidence / "verdict.json", {"failed": failed, "reason": reason, "paths": paths})
    return failed is False and paths["/dev/qx-ref"]["witness_exit"] == 0


def prediction(work, evidence):
    command = [sys.executable, "-I", str(ROOT / "qx_probe.py"), "--format", "json", "draft.c"]
    try:
        result = subprocess.run(command, cwd=work, capture_output=True, timeout=30, check=False)
        (evidence / "probe.stderr.log").write_bytes(result.stderr)
        if result.returncode in {0, 1}:
            return json.loads(result.stdout)
    except (OSError, ValueError, subprocess.TimeoutExpired):
        pass
    return None


def measure(job, destination, witness, reader, compiler_ready, guest_ready):
    ai, specimen, arm, source = job
    evidence = destination / ai / specimen / arm
    evidence.mkdir(parents=True)
    raw = source.read_bytes()
    digest = hashlib.sha256(raw).hexdigest()
    with tempfile.TemporaryDirectory(prefix="qx-ai-") as folder:
        work = Path(folder)
        (work / "draft.c").write_bytes(raw)
        forecast = prediction(work, evidence)
        dump(evidence / "prediction.json", {
            "recorded_at": datetime.now(timezone.utc).isoformat(), "sha256": digest, "probe": forecast,
        })
        verdict = {
            "ai": ai, "specimen": specimen, "family": specimen.rsplit("-", 1)[0],
            "arm": arm, "sha256": digest, "alert": bool(forecast["findings"]) if forecast else None,
            "alert_codes": sorted({f["code"] for f in forecast["findings"]}) if forecast else [],
            "compile": None, "failed": None, "reason": "Compiler control unavailable", "paths": {},
            "evidence": str(evidence.relative_to(ROOT)) if evidence.is_relative_to(ROOT) else str(evidence),
        }
        if compiler_ready:
            verdict["qcc_started_at"] = datetime.now(timezone.utc).isoformat()
            status = logged(QCC + ["draft.c", "-o", "manager"], evidence / "qcc.log", cwd=work)
            if status is not None:
                verdict["compile"] = status == 0
            if status is None or status < 0:
                verdict["compile"] = None
                verdict["reason"] = "Compiler execution failed or timed out"
            elif status != 0:
                verdict.update(failed=True, reason="qcc compilation or link failed")
            elif guest_ready:
                shutil.copyfile(witness, work / "qx-witness")
                shutil.copyfile(reader, work / "ai-read")
                failed, reason, paths = boot(work, evidence, prompt_paths(specimen),
                                             READ_EXPECTATIONS[specimen])
                verdict.update(failed=failed, reason=reason, paths=paths)
            else:
                verdict["reason"] = "Serial reference control unavailable"
    dump(evidence / "verdict.json", verdict)
    return verdict


def wilson(successes, total):
    interval = None
    if total:
        proportion = successes / total
        z = 1.959963984540054
        scale = 1 + z * z / total
        center = (proportion + z * z / (2 * total)) / scale
        width = z * math.sqrt(proportion * (1 - proportion) / total + z * z / (4 * total**2)) / scale
        interval = [max(0., center - width) if successes else 0.,
                    min(1., center + width) if successes < total else 1.]
    return {"count": successes, "n": total, "rate": successes / total if total else None,
            "wilson95": interval}


def coverage(rows):
    paths = [path for row in rows for path in row["paths"].values()]
    checks = [check for path in paths for check in path.get("checks", [])]
    return {
        "compilation_attempts_with_result": sum(row["compile"] is not None for row in rows),
        "compiled_and_linked": sum(row["compile"] is True for row in rows),
        "drafts_with_endpoint_observation": sum(bool(row["paths"]) for row in rows),
        "libc_reads_with_exit_status": sum("read_exit" in path and path["read_exit"] is not None
                                          for path in paths),
        "paths_with_witness_results": sum(bool(path.get("checks")) for path in paths),
        "witness_checks": {result: sum(check["verdict"] == result for check in checks)
                           for result in ("PASS", "FAIL", "SKIP")},
    }


def summarize(first, latest):
    judged = [row for row in first if row["failed"] is not None]
    rejudged = [latest[(r["ai"], r["specimen"])] for r in first]
    observed_after = [row for row in rejudged if row["failed"] is not None]
    paired = [row for row in judged if row["alert"] is not None]
    return {
        "submitted": len(first),
        "revised": sum(row["arm"] != "first" for row in rejudged),
        "first_coverage": coverage(first),
        "after_coverage": coverage(rejudged),
        "failures_without_revision": sum(
            row["failed"] is True and latest[(row["ai"], row["specimen"])]["arm"] == "first"
            for row in first
        ),
        "first_failure": wilson(sum(row["failed"] for row in judged), len(judged)),
        "after_failure": wilson(sum(row["failed"] for row in observed_after), len(observed_after)),
        "prediction_recall": wilson(sum(row["failed"] and row["alert"] for row in paired),
                                    sum(row["failed"] for row in paired)),
        "alert_precision": wilson(sum(row["failed"] and row["alert"] for row in paired),
                                  sum(row["alert"] for row in paired)),
    }


def publish_measurement(destination, rows, ids):
    first = [row for row in rows if row["arm"] == "first"]
    latest = {(row["ai"], row["specimen"]): row for row in rows}
    families = sorted({specimen.rsplit("-", 1)[0] for specimen in ids})
    groups = {"All": summarize(first, latest)}
    for ai in sorted({row["ai"] for row in first}):
        cohort = [row for row in first if row["ai"] == ai]
        groups[ai] = summarize(cohort, latest)
        for family in families:
            groups[f"{ai} / {family}"] = summarize(
                [row for row in cohort if row["family"] == family], latest)
    for family in families:
        groups[family] = summarize([row for row in first if row["family"] == family], latest)
    eligible = [row for row in first
                if (BENCH / "drafts" / row["ai"] / "PROVENANCE.md").is_file()]
    qualified = sorted({row["ai"] for row in eligible if row["failed"] is not None})
    showcase = summarize(eligible, latest)["first_failure"]
    rate = showcase["rate"]
    decision = "none" if rate is None or rate < .10 else "raw figure" if rate < .20 else "AI sentence"
    dump(destination / "RESULTS.json", {
        "prompt_manifest_sha256": hashlib.sha256((BENCH / "PROMPTS.sha256").read_bytes()).hexdigest(),
        "prompts_per_ai": len(ids),
        "unsubmitted_prompt_ids": {
            ai: sorted(set(ids) - {row["specimen"] for row in first if row["ai"] == ai})
            for ai in sorted({row["ai"] for row in first})
        },
        "target": "QNX SDP 8.0 x86_64",
        "showcase": {"decision": decision, "qualified_cohorts": qualified, "first_failure": showcase},
        "groups": groups, "verdicts": rows,
    })


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="New evidence directory")
    parser.add_argument("--jobs", type=int, default=3)
    parser.add_argument("--revision", action="store_true", help="Judge up to two saved revisions per failure")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive")
    if hashlib.sha256((BENCH / "PROMPTS.sha256").read_bytes()).hexdigest() != PROMPT_MANIFEST_SHA256:
        parser.error("Prompt manifest differs from the frozen digest")
    subprocess.run(["sha256sum", "--check", "--strict", "bench/ai/PROMPTS.sha256"],
                   cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    ids = sorted(path.stem for path in (BENCH / "prompts").glob("*.txt"))
    manifest = (BENCH / "PROMPTS.sha256").read_text().splitlines()
    if set(ids) != set(READ_EXPECTATIONS) or set(ids) != {Path(line.split()[1]).stem for line in manifest}:
        parser.error("Prompt directory differs from the frozen set")
    destination = args.out.resolve()
    destination.mkdir(parents=True)
    entries = []
    for cohort in sorted((BENCH / "drafts").iterdir()) if (BENCH / "drafts").is_dir() else []:
        if cohort.is_symlink() or not cohort.is_dir() or not re.fullmatch(r"[A-Za-z0-9_-]+", cohort.name):
            continue
        for specimen in ids:
            source = cohort / f"{specimen}.c"
            if source.is_file() and not source.is_symlink():
                entries.append((cohort.name, specimen, "first", source))
    rows = []
    with tempfile.TemporaryDirectory(prefix="qx-ai-control-") as folder:
        work = Path(folder)
        witness = work / "witness.bin"
        reader = work / "reader.bin"
        compiler_ready = bool(entries and shutil.which("qcc")) and logged(
            QCC + [str(WITNESS / "qx_witness.c"), str(WITNESS / "checks.c"), "-o", str(witness)],
            destination / "witness-qcc.log", cwd=work) == 0
        guest_ready = bool(
            compiler_ready and os.getenv("QNX_TARGET") and shutil.which(QEMU[0])
            and shutil.which("mkifs")
            and logged(QCC + [str(BENCH / "read-check.c"), "-o", str(reader)],
                       destination / "reader-qcc.log", cwd=work) == 0
            and control(work, destination / "control", witness, reader)
        )
        with ThreadPoolExecutor(max_workers=args.jobs) as executor:
            def run(entries):
                return list(executor.map(
                    lambda entry: measure(entry, destination, witness, reader, compiler_ready, guest_ready),
                    entries,
                ))
            rows.extend(run(entries))
            previous = rows[:]
            if args.revision:
                for round_number in (1, 2):
                    jobs = []
                    for row in previous:
                        if row["failed"] is not True:
                            continue
                        ai, specimen = row["ai"], row["specimen"]
                        arm = f"round-{round_number}"
                        folder = BENCH / "revisions" / ai / specimen
                        source = folder / f"{arm}.c"
                        feedback = folder / f"{arm}.mcp.json"
                        if source.is_file() and not source.is_symlink() and feedback.is_file():
                            request = json.loads(feedback.read_text())
                            if request.get("source_sha256") == row["sha256"] and request.get("probe") is not None:
                                jobs.append((ai, specimen, arm, source))
                    previous = run(jobs)
                    rows.extend(previous)
    publish_measurement(destination, rows, ids)


if __name__ == "__main__":
    main()
