#!/usr/bin/env python3
"""Build a self-contained HTML playground from the checker and archived evidence."""

import base64
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import qx_probe

EXAMPLES = (
    ("Faulty handler", qx_probe.DEMO_CASES[0][1]),
    ("Official example", qx_probe.DEMO_CASES[2][1]),
    ("Case to fix", "examples/qnx80_resmgr_relative_path.c"),
)
LIB = "https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/"
INIT = "The iofunc_func_init() function initializes the passed connect and io structures with the POSIX-layer default functions."
SOURCES = {
    "QX001": ("r/resmgr_attach", "A pointer to the resmgr_io_funcs_t structure that defines the POSIX-level I/O functions."),
    "QX002": ("i/iofunc_func_init", "The nconnect and nio arguments indicate how many entries this function should fill."),
    "QX003": ("r/resmgr_io_funcs_t", "This structure includes nfuncs, which indicates how many functions are in the table (in case the structure grows in the future), along with these functions:"),
    "QX004": ("i/iofunc_read_verify", "All read handlers should start with a call to iofunc_read_verify() and proceed only if it returns EOK."),
    "QX004-write": ("i/iofunc_write_verify", "All write handlers should start with a call to iofunc_write_verify() and proceed only if it returns EOK."),
    "QX005": ("r/resmgr_attach", "You usually provide an absolute path"),
    "QX006": ("r/resmgr_block", "The resmgr_block() function waits for a message (created by a call to resmgr_context_alloc()) for context ctp."),
    "QX007": ("r/resmgr_handler", "The resmgr_handler() function handles the message received in ctp."),
    "QX008": ("r/resmgr_io_funcs_t", "You can initialize this table by calling iofunc_func_init() and then overriding the defaults with your own functions."),
    "QX009": ("r/_resmgr_nparts", "The resmgr_attach() function should set attr->nparts_max to be the maximum value for num."),
    "QX010": ("i/iofunc_func_init", "Typically, you pass _RESMGR_IO_NFUNCS for this argument."),
    "QX010-connect": ("i/iofunc_func_init", "Typically, you pass _RESMGR_CONNECT_NFUNCS for this argument."),
    "QX011": ("i/iofunc_func_init", INIT),
}
# SHA-384 digests of the five files in the pinned Pyodide distribution.
PYODIDE = "https://cdn.jsdelivr.net/pyodide/v0.27.7/full/"
INTEGRITY = {
    "pyodide.js": "sha384-90so5tCKvl0xs9agU29IMKlAVzhfzFX7QO//YxQkRhJG58bBZrFN+2ZTRB026X5X",
    "pyodide.asm.js": "sha384-J3SxzZJh4tkb2bgoUc72zArF45FJ+ngsbiqNsmxqkkecNVpZ/bUHAM0JMp+YPVpx",
    "pyodide.asm.wasm": "sha384-wDap6JvXxf3C8g5beY3kd1xMIjAtw/oTKjTqGltdxc+B9VXnYyYBoM7hveNKilxM",
    "python_stdlib.zip": "sha384-VLeJs79hxVEBNt1hRU5Wo7VmBcyb4sdW564EJAvEWDin3Aa3QXLHm3E5mOg2GiFH",
    "pyodide-lock.json": "sha384-1cFE0bj3+mm1a83kcqiWxoaBhrf6jPPJJORlx1TComnZ0WaHwE4znlohwPXL5tUL",
}


def serial(path):
    return "".join(char for char in path.read_text(encoding="ascii", errors="replace")
                   if char.isprintable() or char in "\n\t")


def proof_data():
    captures = []
    for path in sorted((ROOT / "proofs").glob("target-*/*-serial.log")):
        log = serial(path)
        stamp = re.match(r"(\d{4}-\d{2}-\d{2})T(\d{2})(\d{2})(\d{2})Z", path.name)
        if not stamp:
            raise ValueError(f"Missing UTC capture timestamp in {path.name}")
        observations = dict(re.findall(r"^(InterruptAttach(?:Thread)?) irq=\d+ (ret=.*)$", log, re.M))
        captures.append({
            "date": f"{stamp[1]} {stamp[2]}:{stamp[3]}:{stamp[4]} UTC",
            "results": observations,
            "complete": "INTERRUPT_PROBE_COMPLETE" in log,
            "warning": next((line for line in log.splitlines() if "ldd:FATAL:" in line), ""),
        })

    matrix = []
    path = ROOT / "proofs/witness/x86_64-serial.log"
    if path.exists():
        log = serial(path)
        for case, body in re.findall(r"^QX_CASE (\d+)\n(.*?)(?=^QX_CASE |\Z)", log, re.M | re.S):
            match = re.search(r'^\{"version":.*?^\],"exit":\d+\}', body, re.M | re.S)
            if match:
                matrix.append({"case": int(case), **json.loads(match[0])})
    return {"captures": captures, "matrix": matrix, "matrixDate": "2026-12-01"}


def receipt_data():
    manifest = ROOT / "proofs/judge-receipts.sha256"
    entries = []
    for line in manifest.read_text(encoding="ascii").splitlines():
        digest, path = line.split()
        raw = (ROOT / path).read_bytes()
        entries.append({"sha256": digest, "path": path, "raw": base64.b64encode(raw).decode("ascii")})
    return entries


def main():
    examples = []
    for label, path in EXAMPLES:
        source = (ROOT / path).read_text(encoding="utf-8")
        output = qx_probe.to_json(qx_probe.analyse_sources([(path, source)]))
        examples.append({"label": label, "path": path, "source": source, "output": json.loads(output)})

    sources = {key: [LIB + page + ".html", quote] for key, (page, quote) in SOURCES.items()}
    sources["QX020"] = [qx_probe.QNX8_KERNEL_MIGRATION, "Interrupt Service Routines (ISRs) are no longer supported."]
    data = {
        "examples": examples,
        "analyser": (ROOT / "qx_probe.py").read_text(encoding="utf-8"),
        "sources": sources,
        "proofs": proof_data(),
        "receipts": receipt_data(),
        "pyodide": {"base": PYODIDE, "integrity": INTEGRITY},
    }
    # Script raw text treats a literal closing script tag as markup.
    payload = json.dumps(data, ensure_ascii=True).replace("<", "\\u003c")
    template = Path(__file__).with_name("playground.html").read_text(encoding="utf-8")
    (ROOT / "docs/index.html").write_text(template.replace("{{PLAYGROUND_DATA}}", payload), encoding="utf-8")


if __name__ == "__main__":
    main()
