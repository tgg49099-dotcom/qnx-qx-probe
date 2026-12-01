"""Write the tutorial manager, apply one edit, and display the two checks."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
WORK = Path("build/codelab")
MANAGER = WORK / "manager.c"
STARTER = ROOT / "examples/codelab/manager.c.in"
PROOFS = ROOT / "proofs/codelab"
WIRE = "io.read = io.read64 = ref_read;"
EDITS = (
    ("unknown-xtype", "    if (xtype != _IO_XTYPE_NONE && xtype != _IO_XTYPE_OFFSET)",
     "    if (0)"),
    ("positioned-eof", "        offset = positioned->position.offset;",
     "        offset = positioned->position.offset == ocb->attr->nbytes ? 0 : positioned->position.offset;"),
    ("unknown-devctl", "    return iofunc_devctl_default(ctp, msg, ocb);",
     "    return msg->i.dcmd == QX_UNKNOWN_DCMD ? _RESMGR_NPARTS(0) : iofunc_devctl_default(ctp, msg, ocb);"),
    ("position-preserved", "    if (xtype != _IO_XTYPE_OFFSET)", "    if (1)"),
    ("combine-order", "    return iofunc_lseek_default(ctp, msg, ocb);",
     "    return ctp->rcvid == 0 ? EOK : iofunc_lseek_default(ctp, msg, ocb);"),
    ("zero-read", "    size_t count = requested < available ? (size_t)requested : available;",
     "    size_t count = requested == 0 && available > 0 ? 1 : (requested < available ? (size_t)requested : available);"),
    ("ocb-release", "    --active_ocbs;", "    /* Leave the slot marked in use. */"),
)


def replace_line(source, before, after):
    needle = before + "\n"
    if source.splitlines().count(before) != 1:
        raise ValueError(f"expected exactly one line: {before}")
    return source.replace(needle, after + "\n", 1)


def baseline():
    return replace_line(STARTER.read_text(), "    /* Wire both read slots here. */",
                        "    " + WIRE)


def serial_excerpt(path, step):
    lines = path.read_text(encoding="ascii").splitlines()
    if "QX_MATRIX_COMPLETE" not in lines or any("FATAL:" in line for line in lines):
        raise ValueError(f"incomplete guest run: {path}")
    if not any(re.search(r"^QNX \S+ 8\.0\.0 .*\bx86_64\b", line.lstrip("\x11")) for line in lines):
        raise ValueError(f"expected the QNX 8.0 x86-64 guest: {path}")
    reports = [line for line in lines if re.match(r"^(PASS|FAIL|SKIP) ", line)]
    verdicts = [line.split()[1] for line in reports if not line.startswith("PASS ")]
    expected = [EDITS[step - 1][0]] if step else []
    if len(reports) != 10 or verdicts != expected:
        raise ValueError(f"unexpected guest verdicts: {path}: {reports}")
    if step:
        report = next(line for line in reports if line.split()[1] == expected[0])
        if not report.startswith("FAIL "):
            raise ValueError(f"expected a failed check: {report}")
        result = [report]
    else:
        readback = lines[lines.index("QX_READBACK") + 1]
        if readback != "QNX witness":
            raise ValueError(f"unexpected readback: {readback}")
        result = [readback, *reports]
    status = f"QX_EXIT {int(bool(step))}"
    if lines.count(status) != 1:
        raise ValueError(f"unexpected guest exit: {path}")
    return "\n".join([*result, status])


def probe():
    run = subprocess.run(
        [sys.executable, "-I", ROOT / "qx_probe.py", MANAGER],
        stdout=subprocess.PIPE, text=True, check=False,
    )
    summary = next(line for line in run.stdout.splitlines() if line.startswith("RESULT:"))
    print(f"QX-PROBE exit {run.returncode}", flush=True)
    print(summary, flush=True)
    if run.returncode != 0:
        raise ValueError(run.stdout)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    init = sub.add_parser("write")
    init.add_argument("read_assignment", choices=[WIRE])
    for action in ("step", "repair"):
        cmd = sub.add_parser(action)
        cmd.add_argument("number", type=int, choices=range(0 if action == "step" else 1, 8))
        if action == "step":
            cmd.add_argument("--sdk", action="store_true")
    args = parser.parse_args()
    if args.action == "write":
        WORK.mkdir(parents=True, exist_ok=True)
        source = replace_line(STARTER.read_text(), "    /* Wire both read slots here. */",
                              "    " + args.read_assignment)
        MANAGER.write_text(source)
        print(f"Wrote {MANAGER.as_posix()}")
        return
    step = args.number
    source = baseline()
    changed = replace_line(source, *EDITS[step - 1][1:]) if step else source
    current = MANAGER.read_text()
    if current not in (source, changed):
        raise ValueError("restore the manager with the write command before changing cases")
    if args.action == "repair":
        if current != changed:
            raise ValueError(f"apply step {step} before repairing it")
        MANAGER.write_text(replace_line(current, *reversed(EDITS[step - 1][1:])))
        print(f"Restored step {step}")
        probe()
        return
    MANAGER.write_text(changed)
    probe()
    if args.sdk or os.environ.get("QX_CODELAB_MODE") == "sdk":
        log = WORK / f"{step}-serial.log"
        run = subprocess.run(
            ["bash", ROOT / "scripts/codelab-qemu.sh", MANAGER, log],
            capture_output=True, text=True, check=False,
        )
        if run.returncode:
            raise ValueError(run.stdout + run.stderr)
        observed = serial_excerpt(log, step)
        archived = PROOFS / log.name
        if archived.is_file() and observed != serial_excerpt(archived, step):
            raise ValueError(f"live output differs from {archived}")
        print(observed)
        return
    print(serial_excerpt(PROOFS / f"{step}-serial.log", step))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(f"codelab: {error}")
