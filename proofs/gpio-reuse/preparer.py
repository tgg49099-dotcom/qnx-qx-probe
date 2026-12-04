"""Prépare quatre variantes à partir du même fichier amont."""
from pathlib import Path
import sys

source = Path(sys.argv[1])
avant = source.read_bytes()
declaration = b"static pthread_mutex_t gpio_fd_mutex;"
fermeture = b"            status = GPIO_ERROR_CLEANING_UP;\n        }"
assert avant.count(declaration) == avant.count(fermeture) == 1
mutex = avant.replace(
    declaration, b"static pthread_mutex_t gpio_fd_mutex = PTHREAD_MUTEX_INITIALIZER;"
)
remise = fermeture + b"\n        else\n        {\n            gpio_fd = -1;\n        }"
fd_seul = avant.replace(fermeture, remise)
apres = mutex.replace(fermeture, remise)
for nom, contenu in (("avant", avant), ("mutex-seul", mutex), ("fd-seul", fd_seul), ("apres", apres)):
    source.with_name(f"rpi_gpio-{nom}.c").write_bytes(contenu)
