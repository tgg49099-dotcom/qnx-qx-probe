#!/usr/bin/env bash
# Execute the fixed transcript below in a fresh clone. Markdown is comparison data.
set -euo pipefail

case "${1:-}" in
    '') sdk=0 ;;
    --sdk) sdk=1 ;;
    *) echo "Usage: $0 [--sdk]" >&2; exit 2 ;;
esac
[[ $# -le 1 ]] || exit 2
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
cd "$scratch"
transcript=$scratch/transcript
: > "$transcript"

prompt() {
    printf '$ %s\n' "$@" >> "$transcript"
}
record() {
    local command=$1
    shift
    prompt "$command"
    "$@" >> "$transcript"
    printf '\n' >> "$transcript"
}

prompt 'export TMPDIR="$PWD"' \
    'git clone --quiet "${QX_CODELAB_REPO:-https://github.com/tgg49099-dotcom/qnx-qx-probe.git}" qnx-qx-probe' \
    'cd qnx-qx-probe' 'unset QX_CODELAB_MODE'
export TMPDIR="$PWD"
QX_CODELAB_REPO=$root
git clone --quiet "$QX_CODELAB_REPO" qnx-qx-probe
cd qnx-qx-probe
unset QX_CODELAB_MODE
printf '\n' >> "$transcript"

if (( sdk )); then
    # shellcheck disable=SC1090
    source "${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh}" >/dev/null
    export QX_CODELAB_MODE=sdk
fi
prompt 'source "${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh}" >/dev/null' \
    'export QX_CODELAB_MODE=sdk'
printf '\n' >> "$transcript"

record "python3 scripts/codelab.py write 'io.read = io.read64 = ref_read;'" \
    python3 scripts/codelab.py write 'io.read = io.read64 = ref_read;'
record 'python3 scripts/codelab.py step 0' python3 scripts/codelab.py step 0
cp build/codelab/manager.c "$scratch/baseline.c"
for step in 1 2 3 4 5 6 7; do
    record "python3 scripts/codelab.py step $step" python3 scripts/codelab.py step "$step"
    cp build/codelab/manager.c "$scratch/step-$step.c"
    record "python3 scripts/codelab.py repair $step" python3 scripts/codelab.py repair "$step"
done
record 'python3 scripts/codelab.py step 0' python3 scripts/codelab.py step 0
prompt 'python3 -I qx_probe.py --format sarif build/codelab/manager.c > qx-probe.sarif'
python3 -I qx_probe.py --format sarif build/codelab/manager.c > qx-probe.sarif
record "python3 -c 'import json; d = json.load(open(\"qx-probe.sarif\")); print(d[\"version\"])'" \
    python3 -c 'import json; d = json.load(open("qx-probe.sarif")); print(d["version"])'

# Rehearse the two workflow run steps consecutively in the same workspace.
python3 scripts/codelab.py write 'io.read = io.read64 = ref_read;' >/dev/null
python3 -I qx_probe.py --format sarif build/codelab/manager.c > qx-probe.sarif

python3 - "$transcript" "$sdk" <<'PY'
from difflib import ndiff, unified_diff
from pathlib import Path
import re
import sys

doc = Path("docs/CODELAB.md").read_text()
blocks = re.findall(r"^\x60{3}console\n(.*?)^\x60{3}$", doc, re.M | re.S)
expected = "\n".join(blocks)
actual = Path(sys.argv[1]).read_text().rstrip("\n") + "\n"
if expected != actual:
    sys.exit("".join(unified_diff(expected.splitlines(True), actual.splitlines(True),
                                 "CODELAB.md", "replayed")))
workflow = re.search(r"^\x60{3}yaml\n(.*?)^\x60{3}$", doc, re.M | re.S).group(1)
runs = re.findall(r"^\s+- run: (.*)$", workflow, re.M)
if runs != [
    "python3 scripts/codelab.py write 'io.read = io.read64 = ref_read;'",
    "python3 -I qx_probe.py --format sarif build/codelab/manager.c > qx-probe.sarif",
]:
    sys.exit("The workflow commands differ from the replayed commands")
diffs = re.findall(r"^\x60{3}diff\n(.*?)^\x60{3}$", doc, re.M | re.S)
scratch = Path(sys.argv[1]).parent
baseline = (scratch / "baseline.c").read_text().splitlines()
observed = []
for step in range(1, 8):
    changed = (scratch / f"step-{step}.c").read_text().splitlines()
    edits = [line[0] + line[2:] for line in ndiff(baseline, changed) if line[0] in "-+"]
    if len(edits) != 2:
        sys.exit(f"Step {step} does not replace exactly one line")
    observed.append("\n".join(edits) + "\n")
if diffs != observed:
    sys.exit("The seven documented edits differ from the edited source")
print(f"Codelab verified: {len(blocks)} console blocks and 2 workflow commands"
      f" ({'SDK/QEMU' if sys.argv[2] == '1' else 'recorded serial'}).")
PY
