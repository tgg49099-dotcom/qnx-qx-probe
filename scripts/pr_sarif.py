"""Scan the pull request's C blobs without executing any of its code."""
import os
from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import quote_from_bytes

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from qx_probe import analyse_sources, to_sarif


def git(*args):
    return subprocess.check_output(["git", *args])


def main(base, head):
    if any(not re.fullmatch(r"[a-f0-9]{40,64}", commit) for commit in (base, head)):
        raise SystemExit("Expected full Git commit IDs.")
    paths = git("diff", "--name-only", "-z", "--diff-filter=ACMRT",
                f"{base}...{head}", "--", "*.c")
    sources = []
    for path in filter(None, paths.split(b"\0")):
        name = os.fsdecode(path)
        raw = git("cat-file", "blob", f"{head}:{name}")
        sources.append((quote_from_bytes(path), raw.decode("utf-8", errors="replace")))
    Path("qx-probe.sarif").write_text(to_sarif(analyse_sources(sources)) + "\n",
                                    encoding="utf-8")


if __name__ == "__main__":
    main(*sys.argv[1:])
