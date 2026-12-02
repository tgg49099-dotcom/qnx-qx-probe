import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class PullRequestSarif(unittest.TestCase):
    def test_scans_changed_c_blobs_and_writes_valid_locations(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)

            def git(*args):
                return subprocess.check_output(["git", "-c", "user.name=Test",
                                                "-c", "user.email=test@example.invalid",
                                                *args], cwd=root, text=True).strip()

            git("init", "-q")
            git("commit", "-qm", "Base", "--allow-empty")
            base = git("rev-parse", "HEAD")
            broken = (ROOT / "tests/fixtures/qnx80_resmgr_qx004_no_gate.c").read_bytes()
            (root / "changed handler.c").write_bytes(broken)
            (root / "ignored.txt").write_bytes(broken)
            git("add", ".")
            git("commit", "-qm", "Change")
            head = git("rev-parse", "HEAD")
            (root / "changed handler.c").unlink()

            def scan(parent):
                subprocess.run([sys.executable, "-B", str(ROOT / "scripts/pr_sarif.py"),
                                parent, head], cwd=root, check=True)
                payload = json.loads((root / "qx-probe.sarif").read_text(encoding="utf-8"))
                self.assertEqual(payload["version"], "2.1.0")
                self.assertTrue(payload["$schema"].endswith("/sarif-2.1.0.json"))
                self.assertEqual(len(payload["runs"]), 1)
                return payload["runs"][0]

            run = scan(base)
            driver = run["tool"]["driver"]
            self.assertEqual(driver["name"], "QX-PROBE")
            warnings = [result for result in run["results"] if result["level"] == "warning"]
            self.assertEqual([result["ruleId"] for result in warnings], ["QX004"])
            for result in run["results"]:
                self.assertEqual(driver["rules"][result["ruleIndex"]]["id"], result["ruleId"])
                place = result["locations"][0]["physicalLocation"]
                self.assertEqual(place["artifactLocation"]["uri"], "changed%20handler.c")
                self.assertGreaterEqual(place["region"]["startLine"], 1)
            self.assertEqual(scan(head)["results"], [])
