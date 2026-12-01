#!/usr/bin/env bash
set -eo pipefail
export TMPDIR=/work/tmp
mkdir -p "$TMPDIR"
if [[ -z ${QNX_TARGET:-} && -r ${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh} ]]; then
    source "${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh}" >/dev/null
fi
exec python3 -I "$(dirname -- "$0")/judge.py" "$@"
