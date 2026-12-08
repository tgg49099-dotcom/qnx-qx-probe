"""Replayed target evidence and the prove CLI require no SDK."""
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest

import qx_probe
import qx_prove

ROOT = Path(qx_prove.__file__).parent
FIXTURES = ROOT / "witness/receipt-fixtures"
ARCHIVES = ROOT / "proofs/receipts"


class ProveTests(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.work = Path(scratch.name)
        self.output = self.work / "result.sarif"
        runpy.run_path(str(FIXTURES / "make-variants.py"))["make_variants"](self.work)
        self.reference = FIXTURES / "reference.c"
        self.read_fault = self.work / "variant-01.c"
        self.env = dict(os.environ, QNX_HOST=str(self.work / "missing"),
                        QNX_TARGET=str(self.work / "missing"))

    def invoke(self, source, *options, archive=ARCHIVES):
        return subprocess.run(
            [sys.executable, "-I", "-X", "utf8", str(ROOT / "qx_probe.py"), "prove", str(source),
             "--receipts", str(archive), "--sarif", str(self.output), *options],
            cwd=self.work, env=self.env, capture_output=True, text=True, timeout=10,
        )

    def results(self):
        doc = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(doc["version"], "2.1.0")
        return doc["runs"][0]["results"]

    def copy_evidence(self):
        source_hash = qx_prove.sha256(self.read_fault.read_bytes())
        key = qx_prove.sha256(qx_prove.json_bytes([self.read_fault.name, source_hash, "/dev/qx-ref"]))
        archive = self.work / "receipts"
        shutil.copytree(ARCHIVES / key, archive / key)
        directory = archive / key / (archive / key / "current").read_text().strip()
        return archive, directory

    def test_reference_has_ten_passes_and_no_findings(self):
        result = self.invoke(self.reference, "--replay")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.count("\nPASS "), 10)
        self.assertEqual(self.results(), [])

    def test_implicit_replay_without_sdk(self):
        result = self.invoke(self.read_fault)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("REPLAY (SDK not found)", result.stdout)
        self.assertEqual(self.results()[0]["properties"]["targetMode"], "REPLAY")

    def test_red_receipts_for_read_and_write(self):
        for number, check in ((1, "read-access"), (2, "write-access")):
            with self.subTest(check=check):
                source = self.work / f"variant-{number:02}.c"
                result = self.invoke(source, "--replay")
                self.assertEqual(result.returncode, 0, result.stderr)
                finding, = self.results()
                receipt = finding["properties"]["targetReceipt"]
                self.assertEqual(receipt["rule"], "QX004")
                self.assertEqual(receipt["file"], source.name)
                self.assertEqual(receipt["line"], finding["locations"][0]["physicalLocation"]["region"]["startLine"])
                self.assertEqual(receipt["prediction"], "FAIL")
                self.assertEqual(receipt["observation"]["id"], check)
                self.assertEqual(receipt["observation"]["verdict"], "FAIL")
                self.assertEqual(receipt["sourceSha256"], qx_prove.sha256(source.read_bytes()))

    def test_unmapped_native_failures_have_no_fake_receipts(self):
        for number, check in enumerate(qx_prove.CHECKS[2:], 3):
            with self.subTest(check=check):
                result = self.invoke(self.work / f"variant-{number:02}.c", "--replay")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(f"FAIL {check}", result.stdout)
                self.assertEqual(result.stdout.count("\nPASS "), 9)
                self.assertEqual(self.results(), [])
                run = json.loads(self.output.read_bytes())["runs"][0]
                execution = run["properties"]["targetExecution"]
                failed = [item["id"] for item in execution["checks"] if item["verdict"] == "FAIL"]
                self.assertEqual(failed, [check])

    def test_unmapped_static_finding(self):
        finding = qx_probe.Finding("ERROR", "QX009", "candidate.c", "IOV", 12)
        receipts, properties = qx_prove.receipts_for("candidate.c", [finding], {}, [], False)
        self.assertEqual(receipts, {})
        self.assertEqual(properties, [{"targetStatus": "not verifiable on target"}])

    def test_altered_receipt_is_rejected(self):
        archive, directory = self.copy_evidence()
        receipt, = directory.glob("*.json")
        payload = json.loads(receipt.read_bytes())
        payload["observation"]["verdict"] = "PASS"
        receipt.write_bytes(qx_prove.json_bytes(payload))
        result = self.invoke(self.read_fault, "--replay", archive=archive)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("tampered receipt", result.stderr)
        self.assertFalse(self.output.exists())

    def test_missing_receipt_is_rejected(self):
        archive, directory = self.copy_evidence()
        receipt, = directory.glob("*.json")
        receipt.unlink()
        self.assertNotEqual(self.invoke(self.read_fault, "--replay", archive=archive).returncode, 0)

    def test_altered_serial_is_rejected(self):
        archive, directory = self.copy_evidence()
        serial = directory / "serial.log"
        serial.write_bytes(serial.read_bytes() + b"\x11")
        result = self.invoke(self.read_fault, "--replay", archive=archive)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("tampered serial log", result.stderr)

    def test_changed_source_is_rejected(self):
        self.read_fault.write_bytes(self.read_fault.read_bytes() + b"\n")
        result = self.invoke(self.read_fault, "--replay")
        self.assertEqual(result.returncode, 2)
        self.assertIn("No archived receipt for this file", result.stderr)
        self.assertIn("witness/receipt-fixtures/reference.c --replay", result.stderr)
        self.assertNotIn("Errno", result.stderr)

    def test_replay_preserves_target_timestamp_and_serial_hash(self):
        archive, directory = self.copy_evidence()
        archived, = directory.glob("*.json")
        result = self.invoke(self.read_fault, "--replay", archive=archive)
        self.assertEqual(result.returncode, 0, result.stderr)
        receipt = self.results()[0]["properties"]["targetReceipt"]
        self.assertEqual(receipt, json.loads(archived.read_bytes()))
        self.assertEqual(receipt["serialSha256"], qx_prove.sha256((directory / "serial.log").read_bytes()))
        self.assertRegex(receipt["qnxVersion"], r"^8\.0\.\d+$")
