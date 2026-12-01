from contextlib import redirect_stdout
import io
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import qx_probe


class OfflineDemo(unittest.TestCase):
    def test_four_acts_and_missing_archive(self):
        output = io.StringIO()
        with patch.object(qx_probe, "replay_logs", return_value=iter(())):
            with redirect_stdout(output):
                self.assertEqual(qx_probe.main(["qx_probe.py", "--demo"]), 0)
        text = output.getvalue()
        self.assertIn("Act 1 - Faulty resource manager", text)
        self.assertIn("ERROR QX004", text)
        self.assertIn("Act 2 - Corrected resource manager", text)
        self.assertIn("Act 3 - Official documentation example", text)
        self.assertEqual(text.count("Actionable findings: 0"), 2)
        self.assertIn("Act 4 - REPLAY", text)
        self.assertIn("No archived target serial logs are available.", text)

    def test_replay_preserves_content_and_omits_terminal_controls(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for directory in ("target-2026-12", "rpi-thermal"):
                path = root / "proofs" / directory / "2026-12-01T120000Z-test-serial.log"
                path.parent.mkdir(parents=True)
                path.write_bytes(b"\x11archived line\r\n")
            logs = list(qx_probe.replay_logs(root))
            self.assertEqual(len(logs), 2)
            for name, display in logs:
                self.assertTrue(name.endswith("2026-12-01T120000Z-test-serial.log"))
                self.assertEqual(display, "archived line\n")
