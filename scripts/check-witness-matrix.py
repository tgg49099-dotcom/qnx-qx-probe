"""Check the archived witness fault matrix offline: no SDK, no QEMU, no network.

The serial capture holds eleven witness runs on QNX 8.0.0.  Case 0 is the
reference resource manager.  Cases 1 to 10 are the same manager with one
fault that we seeded ourselves.  The script recounts the verdicts from the
capture and exits 0 when the matrix is complete, 1 when a condition is missing.
The "10/10" line is printed only when every condition holds.

This calibrates the on-target witness.  It says nothing about the recall of
the static analyzer.
"""
import argparse
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_LOG = ROOT / "proofs/witness/x86_64-serial.log"
BANNER = re.compile(r"QNX \S+ 8\.0\.0 ")
CASE = re.compile(r"QX_CASE (\d+)")
SEEDED = range(1, 11)


def read_lines(path):
    """Read bytes and normalise line endings, so CRLF checkouts give the same answer."""
    raw = Path(path).read_bytes().replace(b"\r\n", b"\n").replace(b"\r", b"\n")
    return raw.decode("utf-8", errors="replace").split("\n")


def parse_cases(lines):
    """Return {case number: [check, ...]} from the JSON report of each case."""
    cases = {}
    current = None
    block = None
    for line in lines:
        match = CASE.fullmatch(line)
        if match:
            current = int(match.group(1))
            block = None
        elif current is None:
            continue
        elif block is None and line.startswith('{"version":'):
            block = [line]
        elif block is not None:
            block.append(line)
            if line.startswith("]"):
                if current not in cases:
                    try:
                        cases[current] = json.loads("".join(block))["checks"]
                    except (ValueError, KeyError, TypeError):
                        cases[current] = None
                block = None
    return cases


def verdicts(checks, verdict):
    if not isinstance(checks, list):
        return []
    return [check.get("id") for check in checks
            if isinstance(check, dict) and check.get("verdict") == verdict]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--log", default=str(DEFAULT_LOG),
                        help="serial capture to check (default: the archived capture)")
    options = parser.parse_args(argv)
    try:
        lines = read_lines(options.log)
    except OSError as error:
        print(f"MISSING  cannot read the capture: {error.strerror}")
        return 1

    cases = parse_cases(lines)
    reference = cases.get(0)
    names = [check.get("id") for check in reference] if isinstance(reference, list) else []
    failed_by_case = {number: verdicts(cases.get(number), "FAIL") for number in SEEDED}
    single = [number for number in SEEDED
              if len(failed_by_case[number]) == 1
              and len(cases[number]) == len(names) == 10]
    distinct = {failed_by_case[number][0] for number in single}

    conditions = [
        ("QNX 8.0.0 banner", any(BANNER.search(line) for line in lines)),
        ("QX_MATRIX_COMPLETE marker", "QX_MATRIX_COMPLETE" in lines),
        ("case 0: 10 PASS", len(names) == 10 and len(verdicts(reference, "PASS")) == 10),
        ("cases 1 to 10: one FAIL each, ten different checks",
         sorted(cases) == list(range(11)) and len(single) == 10
         and distinct == set(names) and len(distinct) == 10),
    ]

    print("Witness fault matrix (archived serial capture, QNX 8.0.0)")
    print(f"{'check':<20} {'reference (case 0)':<20} seeded fault")
    for name in names:
        hits = [number for number in SEEDED if failed_by_case[number] == [name]]
        seeded = ", ".join(f"FAIL in case {number}" for number in hits) or "no single FAIL"
        state = "PASS" if name in verdicts(reference, "PASS") else "not PASS"
        print(f"{str(name):<20} {state:<20} {seeded}")
    for label, held in conditions:
        print(f"{'OK     ' if held else 'MISSING'}  {label}")
    complete = all(held for _, held in conditions)
    if complete:
        print(f"{len(distinct)}/10 seeded faults failed exactly one check each, all different")
    else:
        print("matrix incomplete: see the MISSING lines above")
    print("The faults were seeded by us: this calibrates the witness, "
          "not the analyzer's recall.")
    return 0 if complete else 1


if __name__ == "__main__":
    sys.exit(main())
