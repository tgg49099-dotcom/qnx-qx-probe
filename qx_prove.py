"""Execute and replay QNX 8 target evidence for PROBE findings."""
import argparse
from datetime import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
WITNESS = ROOT / "witness"
CHECKS = (
    "read-access", "write-access", "reply-bound", "unknown-xtype",
    "positioned-eof", "unknown-devctl", "position-preserved", "combine-order",
    "zero-read", "ocb-release",
)
COVERAGE = {("QX004", "read"): "read-access", ("QX004", "write"): "write-access"}
SHA256 = re.compile(r"[0-9a-f]{64}")
NO_ARCHIVE = """No archived receipt for this file ({name}, device {device}).
  A replay needs a receipt recorded for this exact file content; a live run needs the QNX SDP 8.0.
  Example that works, from the repository root:
    python3 qx_probe.py prove witness/receipt-fixtures/reference.c --replay"""
DEVICE = re.compile(r"/(?:[A-Za-z0-9_.-]+/)*[A-Za-z0-9_.-]+")


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2, sort_keys=True) + "\n").encode()


def sdk_environment():
    env = os.environ.copy()
    host = Path(env.get("QNX_HOST", "/opt/qnx800/host/linux/x86_64"))
    target = Path(env.get("QNX_TARGET", "/opt/qnx800/target/qnx"))
    env.update(QNX_HOST=str(host), QNX_TARGET=str(target),
               PATH=os.pathsep.join((str(host / "usr/bin"), env.get("PATH", os.defpath))))
    if (target / "x86_64/boot/sys/procnto-smp-instr").is_file() and all(
            shutil.which(tool, path=env["PATH"]) for tool in ("qcc", "mkifs")):
        return env
    return None


def live_run(source, data, device, digest, env, work, serial):
    target = Path(env["QNX_TARGET"]) / "x86_64"
    snapshot = work / "source" / source.name
    snapshot.parent.mkdir()
    snapshot.write_bytes(data)
    qcc = ["qcc", "-Vgcc_ntox86_64", "-O2"]

    def run(command, timeout=60):
        subprocess.run(command, cwd=work, env=env, stdin=subprocess.DEVNULL,
                       check=True, timeout=timeout)

    run([*qcc, "-iquote", str(source.parent.resolve()), "-iquote", str(WITNESS),
         str(snapshot), "-o", "manager"])
    run([*qcc, f'-DQX_SOURCE_SHA256="{digest}"', str(WITNESS / "qx_witness.c"),
         str(WITNESS / "checks.c"), "-o", "qx-witness"])
    (work / "guest.sh").write_text(f"""#!/bin/sh
manager &
pid=$!
if waitfor '{device}' 5; then
    qx-witness --receipt --i-know '{device}'
    echo "QX_EXIT $?"
fi
kill "$pid" 2>/dev/null
echo QX_MATRIX_COMPLETE
""", encoding="ascii")
    (work / "image.build").write_text(f"""[uid=0 gid=0 dperms=0555 perms=0555]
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
{target}/bin/waitfor
sh={target}/bin/ksh
guest.sh=./guest.sh
manager=./manager
qx-witness=./qx-witness
""", encoding="utf-8")
    run(["mkifs", "image.build", "ifs.bin"])
    run([sys.executable, "-I", str(WITNESS / "capture-serial.py"), str(serial),
         "qemu-system-x86_64", "-cpu", "max", "-parallel", "none", "-accel", "tcg",
         "-smp", "2", "-m", "1G", "-display", "none", "-monitor", "none", "-serial",
         "stdio", "-nic", "none", "-kernel", "ifs.bin"], timeout=195)


def read_serial(raw, digest, device):
    # Keep raw bytes intact for hashing. Remove ANSI escapes and control bytes
    # from the copy interpreted by PROBE.
    clean = re.sub(rb"\x1b\[[0-?]*[ -/]*[@-~]", b"", raw)
    clean = re.sub(rb"[\x00-\x09\x0b-\x1f\x7f]", b"", clean).decode("ascii", "replace")
    blocks = list(re.finditer(
        r"^QX_RECEIPT ([^\n]+)\n(\{[^\n]*\n.*?\n\],\"exit\":[0-3]\})\nQX_EXIT ([0-3])\n",
        clean, re.MULTILINE | re.DOTALL,
    ))
    endings = list(re.finditer(r"^QX_MATRIX_COMPLETE$", clean, re.MULTILINE))
    if len(blocks) != 1 or len(re.findall(r"^QX_RECEIPT ", clean, re.MULTILINE)) != 1 or (
            len(endings) != 1 or endings[0].start() < blocks[0].end()):
        raise ValueError("incomplete or ambiguous serial log")
    header, payload, exit_code = blocks[0].groups()
    system, release, machine, timestamp, source_sha, endpoint = header.split()
    if system != "QNX" or not re.fullmatch(r"8\.0\.\d+", release) or machine not in {"x86pc", "x86_64"}:
        raise ValueError("no QNX 8 x86_64 version in the serial log")
    datetime.strptime(timestamp, "%Y-%m-%dT%H:%M:%SZ")
    if (source_sha, endpoint) != (digest, device):
        raise ValueError("the serial log names another source or device")
    doc = json.loads(payload)
    checks = doc["checks"]
    if tuple(check["id"] for check in checks) != CHECKS or doc["version"] != 1:
        raise ValueError("unexpected list of checks")
    verdicts = {check["verdict"] for check in checks}
    expected = 1 if "FAIL" in verdicts else 3 if "SKIP" in verdicts else 0
    if verdicts - {"PASS", "FAIL", "SKIP"} or doc["exit"] != expected or int(exit_code) != expected:
        raise ValueError("inconsistent witness verdict")
    return {"qnxVersion": release, "machine": machine, "timestamp": timestamp,
            "sourceSha256": digest, "serialSha256": sha256(raw), "device": device}, checks


def check_for(finding):
    if finding.level in {"ERROR", "WARN"}:
        return COVERAGE.get((finding.code, finding.where.rsplit(":", 1)[-1]))
    return None


def receipts_for(name, findings, metadata, checks, replay):
    observations = {check["id"]: check for check in checks}
    receipts, properties = {}, []
    for index, finding in enumerate(findings):
        observation = observations.get(check_for(finding))
        if observation is None or observation["verdict"] == "SKIP":
            properties.append({"targetStatus": "not verifiable on target"})
            continue
        receipt = dict(metadata, rule=finding.code, file=name, line=finding.line,
                       prediction="FAIL", observation=observation)
        filename = f"{index:04}-{finding.code}.json"
        receipts[filename] = json_bytes(receipt)
        properties.append({"targetReceipt": receipt, "targetMode": "REPLAY" if replay else "TARGET"})
    return receipts, properties


def verify_receipts(directory, receipts):
    files = {path.name for path in directory.glob("*.json")}
    if files != receipts.keys() or any(
            (directory / name).read_bytes() != content for name, content in receipts.items()):
        raise ValueError("tampered receipt (changed, missing or unexpected)")


def prove(args, analyse, sarif):
    source = args.source
    data = source.read_bytes()
    digest = sha256(data)
    source_text = data.decode("utf-8", "replace").replace("\r\n", "\n").replace("\r", "\n")
    findings = analyse([(str(source), source_text)])
    for finding in findings:
        status = " — not verifiable on target" if check_for(finding) is None else ""
        print(f"{finding.level:5} {finding.code} {finding.loc()}: {finding.message}{status}")
    print(f"{len(findings)} finding(s)")
    key = sha256(json_bytes([source.name, digest, args.device]))
    archive = args.receipts.resolve() / key
    env = None if args.replay else sdk_environment()
    replay = env is None
    if replay:
        print("REPLAY" if args.replay else "REPLAY (SDK not found)", flush=True)
        if not (archive / "current").is_file():
            raise ValueError(NO_ARCHIVE.format(name=source.name, device=args.device))
        serial_sha = (archive / "current").read_text(encoding="ascii").strip()
        if not SHA256.fullmatch(serial_sha):
            raise ValueError("invalid archived serial log hash")
        directory = archive / serial_sha
        raw = (directory / "serial.log").read_bytes()
        if sha256(raw) != serial_sha:
            raise ValueError("tampered serial log")
        metadata, checks = read_serial(raw, digest, args.device)
        receipts, properties = receipts_for(source.name, findings, metadata, checks, replay)
        verify_receipts(directory, receipts)
    else:
        print("QNX 8 TARGET", flush=True)
        archive.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=".prove-", dir=archive) as stage:
            stage = Path(stage)
            work = stage / "build"
            work.mkdir()
            evidence = stage / "evidence"
            evidence.mkdir()
            serial = evidence / "serial.log"
            try:
                live_run(source, data, args.device, digest, env, work, serial)
                metadata, checks = read_serial(serial.read_bytes(), digest, args.device)
            except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError):
                if serial.is_file():
                    failed = tempfile.NamedTemporaryFile(prefix="failed-", suffix="-serial.log",
                                                         dir=archive, delete=False)
                    with failed:
                        failed.write(serial.read_bytes())
                    print(f"Raw log kept in {failed.name}", file=sys.stderr)
                raise
            receipts, properties = receipts_for(source.name, findings, metadata, checks, replay)
            for name, content in receipts.items():
                (evidence / name).write_bytes(content)
            directory = archive / metadata["serialSha256"]
            try:
                evidence.rename(directory)
            except OSError:
                if not directory.is_dir():
                    raise
                if (directory / "serial.log").read_bytes() != serial.read_bytes():
                    raise ValueError("tampered serial log")
                verify_receipts(directory, receipts)
            pointer = stage / "current"
            pointer.write_text(directory.name + "\n", encoding="ascii")
            pointer.replace(archive / "current")
    for item in checks:
        print(f"{item['verdict']:4} {item['id']}")
    for finding, extra in zip(findings, properties):
        if check_for(finding) is None:
            continue
        if "targetReceipt" in extra:
            observation = extra["targetReceipt"]["observation"]
            status = f"{observation['verdict']} ({observation['id']})"
        else:
            status = extra["targetStatus"]
        print(f"{finding.code} {finding.loc()} — {status}")
    document = json.loads(sarif(findings, properties))
    document["runs"][0]["properties"] = {
        "targetMode": "REPLAY" if replay else "TARGET",
        "targetExecution": dict(metadata, file=source.name, checks=checks),
    }
    args.sarif.write_bytes(json_bytes(document))
    print(f"SARIF {args.sarif}")
    return 0


def main(argv, analyse, sarif):
    parser = argparse.ArgumentParser(prog="qx_probe.py prove")
    parser.add_argument("source", type=Path)
    parser.add_argument("--replay", action="store_true")
    parser.add_argument("--device", default="/dev/qx-ref")
    parser.add_argument("--receipts", type=Path, default=ROOT / "proofs/receipts")
    parser.add_argument("--sarif", type=Path, default=Path("qx-probe.sarif"))
    args = parser.parse_args(argv)
    if not DEVICE.fullmatch(args.device):
        parser.error("--device expects an absolute path without spaces")
    try:
        return prove(args, analyse, sarif)
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        print(f"prove: {error}", file=sys.stderr)
        return 2
