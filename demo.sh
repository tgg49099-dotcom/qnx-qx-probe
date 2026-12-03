#!/usr/bin/env bash
set -eo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"

case "${1:-}" in
    "") exec python3 -B scripts/judge-replay.py ;;
    --live) ;;
    *) echo "Usage: ./demo.sh [--live]" >&2; exit 2 ;;
esac
if (( $# != 1 )); then
    echo "Usage: ./demo.sh [--live]" >&2
    exit 2
fi

if [[ "${QNX_SDP:-}" != "" ]]; then
    if [[ -f "$QNX_SDP/qnxsdp-env.sh" ]]; then
        source "$QNX_SDP/qnxsdp-env.sh" >/dev/null
    fi
elif ! command -v qcc >/dev/null && [[ -f "$HOME/qnx800/qnxsdp-env.sh" ]]; then
    source "$HOME/qnx800/qnxsdp-env.sh" >/dev/null
fi

if ! command -v qcc >/dev/null || ! command -v mkifs >/dev/null ||
        [[ ! -d "${QNX_TARGET:-}/x86_64" ]]; then
    echo "The QNX SDP 8.0 x86-64 tools and target files are required for a live run; showing archived evidence."
    exec python3 -B scripts/judge-replay.py
fi
if ! command -v qemu-system-x86_64 >/dev/null; then
    echo "Install qemu-system-x86_64 for the live run." >&2
    exit 2
fi

root=$PWD
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd -- "$work"
target=$QNX_TARGET/x86_64

echo "Building the interrupt API witness with qcc -Vgcc_ntox86_64."
qcc -Vgcc_ntox86_64 -Wall -Wextra -Werror -DWITNESS_IRQ=7 \
    "$root/examples/qnx80_interrupt_witness.c" -o interrupt_witness
cat > image.build <<BUILD
[uid=0 gid=0 dperms=0555 perms=0555]
[image=20m]
[virtual=x86_64,multiboot] boot = {
    "$target/boot/sys/startup-x86" -D8250..115200 -zz
    PATH=/proc/boot LD_LIBRARY_PATH=/proc/boot LDQNX=/proc/boot/ldqnx-64.so.2 "$target/boot/sys/procnto-smp-instr"
}
[+script] startup-script = {
    devc-ser8250 -e
    waitfor /dev/ser1 10
    reopen /dev/ser1
    interrupt_witness
}
"$target/lib/libc.so.6"
"$target/lib/libsecpol.so.1"
"$target/lib/libgcc_s.so.1"
"$target/lib/libfsnotify.so.1"
"$target/usr/lib/ldqnx-64.so.2"
"$target/sbin/devc-ser8250"
interrupt_witness=./interrupt_witness
BUILD
mkifs image.build ifs.bin

echo "Booting QNX 8.0 under QEMU with a serial console."
python3 -B "$root/scripts/demo_serial.py" ifs.bin
