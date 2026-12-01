"""Run the QNX interrupt witness and report the serial observations."""
import os
import re
import selectors
import subprocess
import sys
import time


def run_guest(image):
    command = [
        "qemu-system-x86_64", "-cpu", "max", "-accel", "tcg", "-smp", "2",
        "-m", "1G", "-parallel", "none", "-display", "none", "-monitor", "none",
        "-serial", "stdio", "-nic", "none", "-kernel", image,
    ]
    completed = re.compile(rb"(?m)^INTERRUPT_PROBE_COMPLETE\r?\n")
    output = bytearray()
    deadline = time.monotonic() + 90
    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE) as vm:
        try:
            with selectors.DefaultSelector() as selector:
                selector.register(vm.stdout, selectors.EVENT_READ)
                while not completed.search(output):
                    remaining = deadline - time.monotonic()
                    if remaining <= 0 or not selector.select(remaining):
                        raise SystemExit("Timed out waiting for the QNX serial witness.")
                    chunk = os.read(vm.stdout.fileno(), 4096)
                    if not chunk:
                        raise SystemExit("The QNX serial console closed before the witness finished.")
                    output.extend(chunk)
                    display = chunk.decode("ascii", errors="replace")
                    print("".join(c for c in display if c.isprintable() or c in "\r\n\t"),
                          end="", flush=True)
        finally:
            if vm.poll() is None:
                vm.terminate()
                try:
                    vm.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    vm.kill()
                    vm.wait()
    return "".join(c for c in output.decode("ascii", errors="replace")
                   if c.isprintable() or c in "\r\n\t")


def main(image):
    output = run_guest(image)
    if not re.search(r"(?m)^QNX 8\.0(?:\.\d+)?[ \r]", output):
        raise SystemExit("The guest did not identify itself as QNX 8.0.")
    print("\nAPI                    | predicted              | observed")
    print("-----------------------|------------------------|---------------------------")
    for api, prediction in (("InterruptAttach", "legacy ISR unsupported"),
                            ("InterruptAttachThread", "thread attach supported")):
        result = re.search(rf"(?m)^{api} irq=\d+ (ret=-?\d+ errno=\d+ \([^\r\n]*\))", output)
        if result is None:
            raise SystemExit(f"The serial console did not report {api}.")
        print(f"{api:22} | {prediction:22} | {result[1]}")
    print("QEMU stopped.")


if __name__ == "__main__":
    main(sys.argv[1])
