#!/usr/bin/env bash
# Replays the GPIO descriptor-reuse proof (see README.md in this folder).
# Usage: ./rejouer.sh [OUTPUT_DIR]   (default: ./rejeu-v3)
# Some names stay French because the archived logs record them:
#   rejouer = replay, rejeu = replay run, amont = upstream (GPIO_AMONT, ./amont),
#   preuve-gpio-qnx = gpio-qnx-proof (temporary folder), gpio-essai = GPIO test
#   server, deux-cycles = two cycles, preparer.py = prepare variants,
#   variants: avant = before, mutex-seul = mutex only, fd-seul = descriptor
#   reset only, apres = after (both changes); code-retour = exit code, brut = raw.
set -eo pipefail
export LC_ALL=C
here=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
out=$(realpath -m -- "${1:-$here/rejeu-v3}")
mkdir -p "$out"
scratch=$(mktemp -d /tmp/preuve-gpio-qnx.XXXXXXXX)
trap 'rm -rf -- "$scratch"' EXIT
export TMPDIR="$scratch"
upstream=${GPIO_AMONT:-"$here/amont"}
qx=${QX_DEPOT:-"$here/../code/qnx-qx-probe"}
if [[ -f "$here/../../qx_probe.py" ]]; then
    qx=${QX_DEPOT:-"$here/../.."}
fi
qx=$(realpath "$qx")
commit=5ef8da369310182a9eaab72b9727082921432056
if [[ ! -d "$upstream/.git" ]]; then
    git clone --no-checkout https://gitlab.com/qnx/projects/ros2-multi-imu-demo.git "$scratch/amont"
    upstream="$scratch/amont"
fi
upstream=$(realpath "$upstream")
cd "$scratch"
git -C "$upstream" archive "$commit" src/common/rpi_gpio src/common/system/gpio | tar -xf -
lib="$scratch/src/common/rpi_gpio"
gpio="$scratch/src/common/system/gpio"
for revision in ba726a8 e46ad89; do
    mkdir "$revision"
    git -C "$qx" archive "$revision" | tar -xf - -C "$revision"
    qx_status=0
    python3 "$revision/qx_probe.py" "$lib/rpi_gpio.c" > "$out/qx-probe-$revision.brut.log" 2>&1 || qx_status=$?
    printf '%s\n' "$qx_status" > "$out/qx-probe-$revision.code-retour"
done
python3 "$here/preparer.py" "$lib/rpi_gpio.c"
source "${QNX_ENV:-/opt/qnx800/qnxsdp-env.sh}"
mkdir -p image/local/snippets
cd image
(
    set -x
    qcc -Vgcc_ntox86_64 -Wall -Wextra -I"$gpio" "$here/gpio-essai.c" -o "$scratch/gpio-essai"
    for variant in avant mutex-seul fd-seul apres; do
        qcc -Vgcc_ntox86_64 -I"$gpio" -c "$lib/rpi_gpio-$variant.c" -o "$scratch/rpi_gpio-$variant.o"
        "$QNX_HOST/usr/bin/ntox86_64-ar" rcs "$scratch/librpi_gpio-$variant.a" "$scratch/rpi_gpio-$variant.o"
        qcc -Vgcc_ntox86_64 -Wall -Wextra -I"$lib" "$here/deux-cycles.c" \
            "$scratch/librpi_gpio-$variant.a" -o "$scratch/test-$variant"
    done
    cat > local/snippets/ifs_files.custom <<FILES
[perms=0755] gpio-essai=$scratch/gpio-essai
[perms=0755] test-avant=$scratch/test-avant
[perms=0755] test-mutex-seul=$scratch/test-mutex-seul
[perms=0755] test-fd-seul=$scratch/test-fd-seul
[perms=0755] test-apres=$scratch/test-apres
[perms=0755] cycles-qnx.sh=$here/cycles-qnx.sh
FILES
    printf '/bin/sh /proc/boot/cycles-qnx.sh\n' > local/snippets/post_start.custom
    mkqnximage --type=qemu --arch=x86_64 --build
) 2>&1 | tee "$out/compilation.brut.log"
python3 "$here/console.py" "$out" \
    qemu-system-x86_64 -smp 2 -cpu max -m 1G \
    -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
    -kernel output/ifs.bin -display none -serial stdio -monitor none -nic none
