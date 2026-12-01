#!/usr/bin/env bash
# Build the tutorial's resource manager and witness into a serial-only QNX IFS.
set -euo pipefail

if [[ $# != 2 || -z ${QNX_TARGET:-} ]]; then
    echo "Usage (with the QNX SDP environment loaded): $0 source.c serial.log" >&2
    exit 2
fi
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
source_file=$(realpath -- "$1")
log_file=$(realpath -m -- "$2")
target=$QNX_TARGET/x86_64
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"

qcc -Vgcc_ntox86_64 -Wall -Wextra -Werror -O2 -I "$root/witness" \
    "$source_file" -o manager
qcc -Vgcc_ntox86_64 -Wall -Wextra -Werror -O2 \
    "$root/witness/qx_witness.c" "$root/witness/checks.c" -o qx-witness
cat > guest.sh <<'GUEST'
#!/bin/sh
toybox uname -a
manager &
pid=$!
waitfor /dev/qx-ref 5 || exit 2
echo QX_READBACK
toybox cat /dev/qx-ref
qx-witness /dev/qx-ref
echo "QX_EXIT $?"
kill "$pid"
echo QX_MATRIX_COMPLETE
GUEST
cat > image.build <<BUILD
[uid=0 gid=0 dperms=0555 perms=0555]
[image=20m]
[virtual=x86_64,multiboot] boot = {
    "$target/boot/sys/startup-x86" -D8250..115200 -zz
    PATH=/proc/boot LD_LIBRARY_PATH=/proc/boot LDQNX=/proc/boot/ldqnx-64.so.2 $target/boot/sys/procnto-smp-instr
}
[+script] startup-script = {
    devc-ser8250 -e
    waitfor /dev/ser1 10
    reopen /dev/ser1
    sh /proc/boot/guest.sh
}
$target/lib/libc.so.6
$target/lib/libsecpol.so.1
$target/lib/libfsnotify.so.1
$target/lib/libm.so.3
$target/usr/lib/libz.so.2
$target/lib/libgcc_s.so.1
$target/usr/lib/ldqnx-64.so.2
$target/sbin/devc-ser8250
$target/usr/bin/toybox
$target/bin/waitfor
sh=$target/bin/ksh
guest.sh=./guest.sh
manager=./manager
qx-witness=./qx-witness
BUILD
mkifs image.build ifs.bin

python3 "$root/witness/capture-serial.py" "$log_file" \
    qemu-system-x86_64 -cpu max -parallel none -accel tcg -smp 2 -m 1G \
    -display none -monitor none -serial stdio -nic none -kernel ifs.bin
