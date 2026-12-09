"""Capture the raw QEMU console and extract the four blocks without changing them.

The guest prints French markers kept byte-identical to the archived logs:
"fin" = end, "retour" = exit code, "essai" = test; the variant names are
explained in rejouer.sh.
"""
import os
from pathlib import Path
import re
import selectors
import subprocess
import sys
import time

destination = Path(sys.argv[1])
command = sys.argv[2:]
variant_names = ("avant", "mutex-seul", "fd-seul", "apres")
end_marker = b"=== fin essai GPIO ==="
output = bytearray()

with (destination / "qemu.brut.log").open("wb") as log:
    with subprocess.Popen(
        command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    ) as qemu, selectors.DefaultSelector() as selector:
        selector.register(qemu.stdout, selectors.EVENT_READ)
        deadline = time.monotonic() + 240
        try:
            while end_marker not in output:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not selector.select(remaining):
                    sys.exit("QEMU timed out before the end of the test")
                chunk = os.read(qemu.stdout.fileno(), 65536)
                if not chunk:
                    sys.exit(f"QEMU stopped before the end of the test (code {qemu.wait()})")
                log.write(chunk)
                log.flush()
                output.extend(chunk)
        finally:
            if qemu.poll() is None:
                qemu.terminate()
                try:
                    qemu.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    qemu.kill()

results = {}
for name in variant_names:
    marker = name.encode()
    pattern = rb"(?m)^=== " + marker + rb" ===\r?\n.*?^=== fin " + marker + rb" ===\r?\n"
    block = re.search(pattern, output, re.DOTALL)
    if block is None:
        sys.exit(f"Block missing from the QEMU console: {name}")
    raw = block.group()
    (destination / f"{name}.brut.log").write_bytes(raw)
    codes = re.findall(rb"(?m)^cycle (\d+) setup=(-?\d+) cleanup=(-?\d+)\r?$", raw)
    exit_code = re.findall(rb"(?m)^retour=(\d+)\r?$", raw)
    results[name] = (codes, exit_code)

expected_failure = ([(b"1", b"0", b"0"), (b"2", b"-2", b"-5")], [b"1"])
expected_success = ([(b"1", b"0", b"0"), (b"2", b"0", b"0")], [b"0"])
expected = {
    "avant": expected_failure,
    "mutex-seul": expected_failure,
    "fd-seul": expected_success,
    "apres": expected_success,
}
if results != expected:
    sys.exit(f"Results differ from the expected values: {results}")
