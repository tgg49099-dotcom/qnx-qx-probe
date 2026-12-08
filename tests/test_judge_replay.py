"""The offline judge replay explains its verdicts and detects a changed receipt."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = "scripts/judge-replay.py"
MANIFEST = "proofs/judge-receipts.sha256"
INPUTS = (
    SCRIPT, "qx_probe.py", MANIFEST, "bench/target_matrix/results.json",
    "tests/fixtures/benchmark/benchmark-output-20261114.txt",
    "tests/fixtures/qnx80_resmgr_qx004_no_gate.c",
    "examples/qnx80_resmgr_official_example.c",
)
EXPECTED = (
    "1. Upstream: line archived from the benchmark run of 14 November 2026 (today the analyzer prints WARN)",
    "ERROR QX004 rpi-thermal/rpi_thermal.c:465: resmgr_read() never calls iofunc_read_verify(): ...",
    "QNX merged the fix on 3 December 2026: https://gitlab.com/qnx/projects/rpi-thermal/-/merge_requests/2",
    "tests/fixtures/qnx80_resmgr_qx004_no_gate.c: 1 WARN QX004",
    "examples/qnx80_resmgr_official_example.c (control): 0 findings",
    "Target verdict (archived receipt): QX004 variant-01.c:39 (generated witness variant), FAIL",
    "Without the check, the QNX 8.0.0 target served a read on a write-only descriptor (value=1, errno=0).",
    "Receipt of 2026-12-02T05:09:21Z: proofs/receipts/",
    "/0000-QX004.json",
    "On-target checks so far: QX004 only (1 of 12 matrix rules)",
    "QX004 rule: 3 confirmed, 0 false alarms, 24 correct silences, 1 miss, 0 undetermined",
    "Whole matrix: 3 confirmed, 0 false alarms, 8 correct silences, 17 misses, 0 undetermined",
    "the preset overall threshold was not met",
    "Source: bench/target_matrix/results.json (analyzer 124e7e5, run of 2026-12-02)",
    "Analyzer recall on real drivers: unknown",
    "2 receipts verified, 0 tampered",
    "Next: EVIDENCE.md, then python3 -B demo/serve.py",
)


def receipts(root):
    """Receipt paths named by the manifest, read as bytes."""
    lines = (root / MANIFEST).read_bytes().decode("ascii").splitlines()
    return [root / line.split()[1] for line in lines]


def replay(root):
    return subprocess.run([sys.executable, "-I", "-B", str(root / SCRIPT)], cwd=root,
                          capture_output=True, timeout=60)


class JudgeReplayTests(unittest.TestCase):
    def copy_of_inputs(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        copy = Path(scratch.name)
        for name in INPUTS:
            (copy / name).parent.mkdir(parents=True, exist_ok=True)
            (copy / name).write_bytes((ROOT / name).read_bytes())
        for receipt in receipts(ROOT):
            shutil.copytree(receipt.parent, copy / receipt.parent.relative_to(ROOT))
        return copy

    def test_replay_explains_its_verdicts(self):
        result = replay(ROOT)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stderr, b"")
        text = result.stdout.decode("ascii")  # ASCII only, on every platform
        lines = text.splitlines()
        self.assertLessEqual(len(lines), 20)
        self.assertLessEqual(max(map(len, lines)), 110)
        for phrase in EXPECTED:
            with self.subTest(phrase=phrase):
                self.assertIn(phrase, text)
        self.assertNotIn("TAMPERED", text)
        self.assertNotIn("threshold missed", text)

    def test_copy_of_the_archive_replays(self):
        result = replay(self.copy_of_inputs())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(b"2 receipts verified, 0 tampered", result.stdout)

    def test_one_changed_byte_in_a_receipt_is_reported(self):
        for index in range(len(receipts(ROOT))):
            with self.subTest(receipt=index):
                copy = self.copy_of_inputs()
                receipt = receipts(copy)[index]
                data = bytearray(receipt.read_bytes())
                data[len(data) // 2] ^= 1
                receipt.write_bytes(bytes(data))
                result = replay(copy)
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertIn(b"TAMPERED", result.stdout)
                self.assertIn(b"1 receipt verified, 1 tampered", result.stdout)

    def test_changed_serial_log_is_reported(self):
        copy = self.copy_of_inputs()
        serial = receipts(copy)[0].with_name("serial.log")
        serial.write_bytes(serial.read_bytes() + b"\n")
        result = replay(copy)
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn(b"1 receipt verified, 1 tampered", result.stdout)


if __name__ == "__main__":
    unittest.main()
