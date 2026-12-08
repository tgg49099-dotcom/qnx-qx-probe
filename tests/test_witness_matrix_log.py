"""The archived witness fault matrix is checked offline, and an altered verdict is refused."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "scripts/check-witness-matrix.py"
LOG = ROOT / "proofs/witness/x86_64-serial.log"


def check(*options):
    return subprocess.run([sys.executable, "-I", "-B", str(SCRIPT), *options],
                          capture_output=True, text=True, timeout=30)


class WitnessMatrixLogTests(unittest.TestCase):
    def test_archived_capture_holds_the_complete_matrix(self):
        result = check()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("10/10", result.stdout)

    def test_reference_pass_changed_to_fail_is_refused(self):
        raw = LOG.read_bytes()
        needle = b'"verdict":"PASS"'
        reference = raw.index(b"QX_CASE 0")
        position = raw.index(needle, reference)
        self.assertLess(position, raw.index(b"QX_CASE 1"))
        altered = raw[:position] + b'"verdict":"FAIL"' + raw[position + len(needle):]
        with tempfile.TemporaryDirectory() as scratch:
            copy = Path(scratch) / "altered-serial.log"
            copy.write_bytes(altered)
            result = check("--log", str(copy))
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn("MISSING  case 0: 10 PASS", result.stdout)
        self.assertIn("matrix incomplete", result.stdout)
        self.assertNotIn("10/10", result.stdout)


if __name__ == "__main__":
    unittest.main()
