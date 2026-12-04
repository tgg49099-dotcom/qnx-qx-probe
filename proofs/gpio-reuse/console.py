"""Capture la console brute et extrait les quatre blocs sans les modifier."""
import os
from pathlib import Path
import re
import selectors
import subprocess
import sys
import time

destination = Path(sys.argv[1])
commande = sys.argv[2:]
nom_variantes = ("avant", "mutex-seul", "fd-seul", "apres")
fin = b"=== fin essai GPIO ==="
sortie = bytearray()

with (destination / "qemu.brut.log").open("wb") as journal:
    with subprocess.Popen(
        commande, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    ) as qemu, selectors.DefaultSelector() as selecteur:
        selecteur.register(qemu.stdout, selectors.EVENT_READ)
        echeance = time.monotonic() + 240
        try:
            while fin not in sortie:
                reste = echeance - time.monotonic()
                if reste <= 0 or not selecteur.select(reste):
                    sys.exit("Délai QEMU dépassé avant la fin du test")
                bloc = os.read(qemu.stdout.fileno(), 65536)
                if not bloc:
                    sys.exit(f"QEMU arrêté avant la fin du test (code {qemu.wait()})")
                journal.write(bloc)
                journal.flush()
                sortie.extend(bloc)
        finally:
            if qemu.poll() is None:
                qemu.terminate()
                try:
                    qemu.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    qemu.kill()

resultats = {}
for nom in nom_variantes:
    marque = nom.encode()
    motif = rb"(?m)^=== " + marque + rb" ===\r?\n.*?^=== fin " + marque + rb" ===\r?\n"
    bloc = re.search(motif, sortie, re.DOTALL)
    if bloc is None:
        sys.exit(f"Bloc absent dans la console QEMU : {nom}")
    brut = bloc.group()
    (destination / f"{nom}.brut.log").write_bytes(brut)
    codes = re.findall(rb"(?m)^cycle (\d+) setup=(-?\d+) cleanup=(-?\d+)\r?$", brut)
    retour = re.findall(rb"(?m)^retour=(\d+)\r?$", brut)
    resultats[nom] = (codes, retour)

echec_attendu = ([(b"1", b"0", b"0"), (b"2", b"-2", b"-5")], [b"1"])
succes_attendu = ([(b"1", b"0", b"0"), (b"2", b"0", b"0")], [b"0"])
attendus = {
    "avant": echec_attendu,
    "mutex-seul": echec_attendu,
    "fd-seul": succes_attendu,
    "apres": succes_attendu,
}
if resultats != attendus:
    sys.exit(f"Résultats différents des valeurs attendues : {resultats}")
