"""Display the archived judge evidence without starting QNX."""
import hashlib
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = ROOT / "proofs/judge-receipts.sha256"
MATRIX = ROOT / "bench/target_matrix/results.json"


def receipt_entries():
    for line in MANIFEST.read_text(encoding="ascii").splitlines():
        digest, path = line.split()
        yield digest, ROOT / path


def main():
    print("REPLAY — archived QNX evidence")
    print("A. Finding and target receipt")
    verified = []
    failures = 0
    for digest, path in receipt_entries():
        try:
            raw = path.read_bytes()
            if hashlib.sha256(raw).hexdigest() != digest:
                raise ValueError("receipt SHA-256 mismatch")
            receipt = json.loads(raw)
            serial_digest = hashlib.sha256(path.with_name("serial.log").read_bytes()).hexdigest()
            if serial_digest != receipt["serialSha256"] or serial_digest != path.parent.name:
                raise ValueError("serial SHA-256 mismatch")
            verified.append((path, receipt))
        except (OSError, ValueError, KeyError) as error:
            print(f"  {path.relative_to(ROOT)}: {error}")
            failures += 1

    for path, receipt in verified:
        observation = receipt["observation"]
        if observation["id"] == "read-access":
            print(f"  {receipt['rule']} {receipt['file']}:{receipt['line']} — missing read verification in the witness")
            print(f"  {receipt['timestamp']} · QNX {receipt['qnxVersion']} x86-64/QEMU · {observation['verdict']}: "
                  f"{observation['detail']} (value={observation['value']}, errno={observation['errno']})")
            print(f"  Receipt: {path.relative_to(ROOT)}")
            break

    print("B. Target matrix")
    matrix = json.loads(MATRIX.read_text(encoding="utf-8"))
    covered = matrix["metrics"]["caché"].keys() - {"Tous contrôles"}
    total = len(covered) + len(matrix["uncovered_rules"])
    print(f"  {len(covered)} of {total} rules checked on target: {', '.join(sorted(covered))}")
    for label, scope in (("Whole matrix", "Tous contrôles"), ("QX004", "QX004")):
        row = matrix["metrics"]["caché"][scope]["PROBE"]
        print(f"  {label} · held-out {row['n']}: TP={row['tp']}, FP={row['fp']}, "
              f"TN={row['tn']}, FN={row['fn']}, undetermined={row['unknown']}")
    if not matrix["global_threshold_passed"]:
        print("  Overall threshold missed")
    print(f"  Archive: {MATRIX.relative_to(ROOT)} (PROBE {matrix['run']['commit'][:7]})")
    print(f"{len(verified)} reçus vérifiés, {failures} altéré")
    return int(bool(failures))


if __name__ == "__main__":
    sys.exit(main())
