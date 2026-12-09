"""Prepare four variants from the same upstream file.

Output names stay French to match the archived logs: avant = before,
mutex-seul = mutex only, fd-seul = descriptor reset only, apres = after.
"""
from pathlib import Path
import sys

source = Path(sys.argv[1])
before = source.read_bytes()
declaration = b"static pthread_mutex_t gpio_fd_mutex;"
closing = b"            status = GPIO_ERROR_CLEANING_UP;\n        }"
assert before.count(declaration) == before.count(closing) == 1
mutex = before.replace(
    declaration, b"static pthread_mutex_t gpio_fd_mutex = PTHREAD_MUTEX_INITIALIZER;"
)
reset = closing + b"\n        else\n        {\n            gpio_fd = -1;\n        }"
fd_only = before.replace(closing, reset)
after = mutex.replace(closing, reset)
for name, content in (("avant", before), ("mutex-seul", mutex), ("fd-seul", fd_only), ("apres", after)):
    source.with_name(f"rpi_gpio-{name}.c").write_bytes(content)
