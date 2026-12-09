"""Explain the archived judge evidence without starting QNX.

Four blocks: the upstream finding, a live scan, the archived target verdict
and the limits.  Exit code 1 when a receipt does not match the manifest.
"""
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from qx_probe import analyse_sources

MANIFEST = "proofs/judge-receipts.sha256"
MATRIX = "bench/target_matrix/results.json"
BENCH_RUN = "tests/fixtures/benchmark/benchmark-output-20261114.txt"
BENCH_LINE = "rpi-thermal/rpi_thermal.c:465"
MERGE = "https://gitlab.com/qnx/projects/rpi-thermal/-/merge_requests/2"
FAULTY = "tests/fixtures/qnx80_resmgr_qx004_no_gate.c"
CONTROL = "examples/qnx80_resmgr_official_example.c"
WIDTH = 110
# The archived matrix keeps its original French keys ("held-out" split and
# "all checks" scope).  They are only looked up, never printed.
HELD_OUT, ALL_CHECKS = "cach\u00e9", "Tous contr\u00f4les"


def say(text=""):
    """Print one ASCII line of at most WIDTH characters."""
    text = text.encode("ascii", "replace").decode("ascii")
    print(text if len(text) <= WIDTH else text[:WIDTH - 3] + "...")


def count(number, noun, plural=None):
    return f"{number} {noun if number == 1 else plural or noun + 's'}"


def short(path):
    """Repository path with each 64-character hash folder cut to 12."""
    parts = path.relative_to(ROOT).parts
    return "/".join(part[:12] + "..." if len(part) == 64 else part for part in parts)


def text_of(relative):
    data = (ROOT / relative).read_bytes().decode("utf-8", "replace")
    return data.replace("\r\n", "\n").replace("\r", "\n")


def upstream():
    # The archived line says ERROR; QX004 is a WARN today (see the dated note in docs/BENCHMARK.md).
    say("1. Upstream: line archived from the benchmark run of 14 November 2026 "
        "(today the analyzer prints WARN)")
    try:
        archived = next(line.strip() for line in text_of(BENCH_RUN).splitlines() if BENCH_LINE in line)
    except (OSError, StopIteration):
        archived = f"(not found in {BENCH_RUN})"
    cut = len(archived) > WIDTH - 3
    while len(archived) > WIDTH - 8 and ": " in archived:
        archived = archived.rsplit(": ", 1)[0]
    if cut:
        archived += ": ..."  # the end of the archived line is left out, and the cut is shown
    say(f"   {archived}")
    say(f"   QNX merged the fix on 3 December 2026: {MERGE}")


def live_scan():
    say("2. Live scan: the analyzer runs now, on this machine")
    for relative, label in ((FAULTY, ""), (CONTROL, " (control)")):
        findings = analyse_sources([(relative, text_of(relative))])
        kinds = Counter(f"{finding.level} {finding.code}" for finding in findings)
        summary = ", ".join(f"{number} {kind}" for kind, number in kinds.items())
        say(f"   {relative}{label}: {summary or '0 findings'}")
        if findings:
            more = f" (+{len(findings) - 1} more)" if len(findings) > 1 else ""
            say(f"     line {findings[0].line}: {findings[0].message.split(';')[0]}{more}")


def verify_receipts():
    """Return the verified (path, receipt) pairs and the number of tampered ones."""
    verified, tampered = [], 0
    for line in (ROOT / MANIFEST).read_bytes().decode("ascii").splitlines():
        digest, relative = line.split()
        path = ROOT / relative
        try:
            raw = path.read_bytes()
            if hashlib.sha256(raw).hexdigest() != digest:
                raise ValueError("receipt SHA-256 differs from the manifest")
            receipt = json.loads(raw)
            serial = hashlib.sha256(path.with_name("serial.log").read_bytes()).hexdigest()
            if serial != receipt["serialSha256"] or serial != path.parent.name:
                raise ValueError("serial log SHA-256 differs from the receipt")
            verified.append((path, receipt))
        except (OSError, ValueError, KeyError) as error:
            reason = error if isinstance(error, ValueError) else "missing or unreadable file"
            say(f"   TAMPERED {short(path)}: {reason}")
            tampered += 1
    return verified, tampered


def target_verdict(verified):
    for path, receipt in verified:
        seen = receipt["observation"]
        if seen["id"] != "read-access":
            continue
        # The receipt files are built by witness/receipt-fixtures/make-variants.py, not stored here.
        origin = " (generated witness variant)" if receipt["file"].startswith("variant-") else ""
        say(f"3. Target verdict (archived receipt): {receipt['rule']} {receipt['file']}:{receipt['line']}"
            f"{origin}, {seen['verdict']}, x86-64/QEMU")
        outcome = "served" if seen["verdict"] == "FAIL" else "refused"
        prefix = "Without the check, the" if seen["verdict"] == "FAIL" else "The"
        say(f"   {prefix} QNX {receipt['qnxVersion']} target {outcome} a read on a write-only descriptor "
            f"(value={seen['value']}, errno={seen['errno']}).")
        say(f"   Receipt of {receipt['timestamp']}: {short(path)}")
        return
    say("3. Target verdict (archived receipt): no verified read receipt to show")


def limits():
    matrix = json.loads((ROOT / MATRIX).read_bytes())
    held_out = matrix["metrics"][HELD_OUT]
    covered = sorted(held_out.keys() - {ALL_CHECKS})
    total = len(covered) + len(matrix["uncovered_rules"])
    say("4. Limits")
    say(f"   On-target checks so far: {', '.join(covered)} only ({len(covered)} of {total} matrix rules)")
    sizes = set()
    for label, scope in ((f"{covered[0]} rule", covered[0]), ("Whole matrix", ALL_CHECKS)):
        row = held_out[scope]["PROBE"]
        sizes.add(row["n"])
        say(f"   {label}: {row['tp']} confirmed, {count(row['fp'], 'false alarm')}, "
            f"{count(row['tn'], 'correct silence')}, {count(row['fn'], 'miss', 'misses')}, "
            f"{row['unknown']} undetermined")
    met = "was met" if matrix["global_threshold_passed"] else "was not met"
    say(f"   {'/'.join(map(str, sorted(sizes)))} held-out variants each; the preset overall threshold {met}")
    run = matrix["run"]
    say(f"   Source: {MATRIX} (analyzer {run['commit'][:7]}, run of {run['started_utc'][:10]})")
    say("   Analyzer recall on real drivers: unknown")


def main():
    say("QX-PROBE offline replay (archived QNX 8.0 evidence; no SDK, no network)")
    upstream()
    live_scan()
    verified, tampered = verify_receipts()
    target_verdict(verified)
    limits()
    say(f"{count(len(verified), 'receipt')} verified, {tampered} tampered")
    say("Next: EVIDENCE.md, then python3 -B demo/serve.py")
    return int(bool(tampered))


if __name__ == "__main__":
    sys.exit(main())
