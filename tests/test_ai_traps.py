"""The AI-draft failure counts are recounted from the archived files, offline."""
from pathlib import Path
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "bench/ai/traps.py"


class AiTrapsTests(unittest.TestCase):
    def test_counts_match_the_archive(self):
        result = subprocess.run([sys.executable, "-I", "-B", str(SCRIPT)],
                                capture_output=True, text=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for sentence in (
            "11 of 20 first drafts failed on QNX 8.0; 1 of 20 after repair",
            "9 of 9 compile failures share one diagnostic",
            "20 of 20 drafts include <sys/dispatch.h> before <sys/iofunc.h>",
        ):
            self.assertIn(sentence, result.stdout)


if __name__ == "__main__":
    unittest.main()
