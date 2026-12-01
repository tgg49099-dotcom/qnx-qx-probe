"""Capture console bytes and stop QEMU after the guest's completion marker."""
import os
import selectors
import subprocess
import sys
import time

log, *command = sys.argv[1:]
deadline = time.monotonic() + 180
pending = b""
with open(log, "wb") as stream, selectors.DefaultSelector() as selector:
    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE) as vm:
        try:
            selector.register(vm.stdout, selectors.EVENT_READ)
            while True:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not selector.select(remaining):
                    sys.exit("Timed out waiting for the QNX matrix")
                chunk = os.read(vm.stdout.fileno(), 4096)
                if not chunk:
                    sys.exit("QEMU closed its console before matrix completion")
                stream.write(chunk)
                lines = (pending + chunk).split(b"\n")
                pending = lines.pop()
                if any(line.rstrip(b"\r") == b"QX_MATRIX_COMPLETE" for line in lines):
                    break
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    vm.kill()
                    vm.wait()
