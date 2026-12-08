"""Recount why the archived AI drafts failed on QNX 8.0, from the published files.

Nothing is measured again: no SDK, no QEMU, no network.  The script reads the
frozen drafts, the archived qcc and serial logs and RESULTS.json, recounts the
failures and what the logs say about them, and exits 0 when the counts match
the archive, 1 otherwise.

One model, 20 drafts: a small sample.  The script describes these drafts and
makes no claim about other models or other code.
"""
import json
from pathlib import Path
import re
import subprocess
import sys

BENCH = Path(__file__).resolve().parent
ROOT = BENCH.parents[1]
DRAFTS = BENCH / "drafts/codex"
EVIDENCE = BENCH / "evidence/codex"
REVISIONS = BENCH / "revisions/codex"
MEMBER = re.compile(r"error: request for member \S+ in something not a structure or union")
ARMS = ["first", "round-1", "round-2"]
OPEN_MEMBER = re.compile(r"error: \S?io_open_t\S? has no member named \S?i\S?$", re.MULTILINE)


def text(path):
    """Read bytes and normalise line endings, so CRLF checkouts give the same answer."""
    raw = Path(path).read_bytes().replace(b"\r\n", b"\n").replace(b"\r", b"\n")
    return raw.decode("utf-8", errors="replace")


def include_line(source, header):
    pattern = re.compile(r"\s*#\s*include\s*<" + re.escape(header) + r">")
    for number, line in enumerate(source.split("\n"), 1):
        if pattern.match(line):
            return number
    return None


def current_findings(drafts):
    """Findings of the analyzer in this checkout on the drafts, or None if it cannot run."""
    try:
        done = subprocess.run(
            [sys.executable, "-I", "-B", str(ROOT / "qx_probe.py"), "--format", "json",
             *(str(path) for path in drafts)],
            capture_output=True, timeout=120, check=False)
        return len(json.loads(done.stdout.decode("utf-8", errors="replace"))["findings"])
    except (OSError, subprocess.TimeoutExpired, ValueError, KeyError, TypeError):
        return None


def main():
    results = json.loads(text(BENCH / "RESULTS.json"))
    prompts = sorted(BENCH.glob("prompts/*.txt"))
    drafts = sorted(DRAFTS.glob("*.c"))
    names = [path.stem for path in drafts]
    sources = {path.stem: text(path) for path in drafts}

    first = {v["specimen"]: v for v in results["verdicts"] if v["arm"] == "first"}
    last = {}
    for verdict in sorted(results["verdicts"], key=lambda v: ARMS.index(v["arm"])):
        last[verdict["specimen"]] = verdict
    failed = sorted(name for name in names if first[name]["failed"])
    no_build = sorted(name for name in failed if not first[name]["compile"])
    on_target = sorted(name for name in failed if first[name]["compile"])
    still_failed = sorted(name for name in names if last[name]["failed"])

    qcc = {name: text(EVIDENCE / name / "first/qcc.log") for name in names}
    shared = [name for name in no_build if MEMBER.search(qcc[name])]
    shared_elsewhere = [name for name in names if name not in no_build and MEMBER.search(qcc[name])]
    void_ocb = [name for name in no_build if "dereferencing 'void *' pointer" in qcc[name]]
    macro = sorted(name for name in names if "RESMGR_OCB_T" in sources[name])
    direct = sorted(name for name in names if "iofunc_ocb_t" in sources[name])
    open_member = sorted(name for name in names if OPEN_MEMBER.search(qcc[name]))

    order = [name for name in names
             if include_line(sources[name], "sys/dispatch.h")
             and include_line(sources[name], "sys/iofunc.h")
             and include_line(sources[name], "sys/dispatch.h") < include_line(sources[name], "sys/iofunc.h")]
    own_order = [name for name in names
                 if include_line(sources[name], "sys/iofunc.h")
                 and include_line(sources[name], "sys/resmgr.h")
                 and include_line(sources[name], "sys/iofunc.h") < include_line(sources[name], "sys/resmgr.h")]

    before = sources["pool-1"].split()
    after = text(REVISIONS / "pool-1/round-1.c").split()
    changed = [(old, new) for old, new in zip(before, after) if old != new]
    one_word = len(before) == len(after) and len(changed) == 1
    repaired = {name: not verdict["failed"] for name, verdict in last.items()}

    flag_lines = [number for number, line in enumerate(sources["interrupt-1"].split("\n"), 1)
                  if "ioflag" in line and "O_RDONLY" in line]
    interrupt_serial = text(EVIDENCE / "interrupt-1/first/serial.log").split("\n")
    refused = [number for number, line in enumerate(interrupt_serial, 1)
               if line == "open: Read-only file system"]
    absent = [line for line in text(EVIDENCE / "paths-1/first/serial.log").split("\n")
              if line.startswith("QX_NO_PATH ")]
    open_dropped = ("connect_funcs.open =" in sources["paths-1"]
                    and "connect_funcs.open =" not in text(REVISIONS / "paths-1/round-1.c"))

    archived = sum(len(json.loads(text(EVIDENCE / name / "first/prediction.json"))["probe"]["findings"])
                   for name in names)
    corroborated = results["groups"]["codex"]["diagnostic_corroboration"]
    today = current_findings(drafts)

    total = len(drafts)
    print("Why the archived AI drafts failed on QNX 8.0 (recounted from the published files)")
    print(f"{len(prompts)} prompts, {total} drafts from one model: a small sample.")
    print(f"{len(failed)} of {total} first drafts failed on QNX 8.0; "
          f"{len(still_failed)} of {total} after repair")
    print(f"  {len(no_build)} did not compile: {', '.join(no_build)}")
    print(f"  {len(on_target)} compiled and failed on the target: {', '.join(on_target)}")
    print(f"  still failing after repair: {', '.join(still_failed)}")
    print(f"{len(shared)} of {len(no_build)} compile failures share one diagnostic")
    print("  \"request for member '...' in something not a structure or union\"")
    print(f"  {len(void_ocb)} of {len(no_build)} of those logs also warn: dereferencing 'void *' pointer")
    print(f"  {len(macro)} drafts name RESMGR_OCB_T; "
          f"{len(set(macro) & set(no_build))} of them are among the {len(no_build)} compile failures")
    print(f"  {len(direct)} drafts name iofunc_ocb_t; "
          f"{len([name for name in direct if first[name]['compile']])} of them compiled")
    print(f"  {len(open_member)} logs also say 'io_open_t' has no member named 'i': "
          f"{', '.join(open_member)}")
    print(f"{len(order)} of {total} drafts include <sys/dispatch.h> before <sys/iofunc.h>")
    print(f"  {len(own_order)} of {total} list <sys/iofunc.h> before their own <sys/resmgr.h> line")
    if one_word:
        print(f"pool-1 repair: one word changed ({changed[0][0]} -> {changed[0][1]}); "
              f"the revision {'passed' if repaired['pool-1'] else 'failed'}")
    else:
        print("pool-1 repair: more than one word changed")
    print(f"interrupt-1: ioflag compared with O_RDONLY on line "
          f"{', '.join(map(str, flag_lines)) or '?'}; the target answered "
          f"'Read-only file system' (serial line {', '.join(map(str, refused)) or '?'})")
    print(f"paths-1: {len(absent)} requested paths never appeared; the repair "
          f"{'drops' if open_dropped else 'keeps'} the draft's own open handler and "
          f"{'passed' if repaired['paths-1'] else 'failed'}; cause not established")
    print(f"Archived analyzer findings on these drafts: {archived}; "
          f"corroborated as a cause of failure: {corroborated['count']} of {corroborated['n']}")
    print("Analyzer in this checkout on the same drafts: "
          + ("not measured" if today is None else f"{today} findings"))

    conditions = [
        ("24 prompts, 20 drafts", len(prompts) == 24 and total == 20),
        ("11 first drafts failed: 9 without a build, 2 on the target",
         (len(failed), len(no_build), len(on_target)) == (11, 9, 2)
         and on_target == ["interrupt-1", "paths-1"]),
        ("1 draft still failing after repair", len(still_failed) == 1),
        ("the 9 compile failures share the diagnostic, and no other draft has it",
         len(shared) == len(no_build) == 9 and not shared_elsewhere and len(void_ocb) == 9),
        ("the drafts naming RESMGR_OCB_T are exactly the 9 compile failures", macro == no_build),
        ("the 11 drafts naming iofunc_ocb_t all compiled",
         len(direct) == 11 and not set(direct) & set(macro)
         and all(first[name]["compile"] for name in direct)),
        ("2 io_open_t member errors, both inside the 9",
         len(open_member) == 2 and set(open_member) <= set(no_build)),
        ("20 drafts include <sys/dispatch.h> before <sys/iofunc.h>", len(order) == 20),
        ("20 drafts list <sys/iofunc.h> before their own <sys/resmgr.h> line", len(own_order) == 20),
        ("pool-1 repaired by one word, and the revision passed", one_word and repaired["pool-1"]),
        ("interrupt-1 evidence present, and its revision passed",
         len(flag_lines) == 1 and len(refused) == 1 and repaired["interrupt-1"]),
        ("paths-1 evidence present, and its revision drops the open handler and passed",
         len(absent) == 2 and open_dropped and repaired["paths-1"]),
        ("115 archived findings, none corroborated",
         archived == corroborated["n"] == 115 and corroborated["count"] == 0),
    ]
    for label, held in conditions:
        print(f"{'OK     ' if held else 'MISSING'}  {label}")
    return 0 if all(held for _, held in conditions) else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError) as error:
        print(f"MISSING  the archive cannot be recounted: {type(error).__name__}: {error}")
        sys.exit(1)
