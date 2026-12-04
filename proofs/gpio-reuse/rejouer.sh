#!/usr/bin/env bash
set -eo pipefail
export LC_ALL=C
racine=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
sorties=$(realpath -m -- "${1:-$racine/rejeu-v3}")
mkdir -p "$sorties"
bac=$(mktemp -d /tmp/preuve-gpio-qnx.XXXXXXXX)
trap 'rm -rf -- "$bac"' EXIT
export TMPDIR="$bac"
amont=${GPIO_AMONT:-"$racine/amont"}
qx=${QX_DEPOT:-"$racine/../code/qnx-qx-probe"}
if [[ -f "$racine/../../qx_probe.py" ]]; then
    qx=${QX_DEPOT:-"$racine/../.."}
fi
qx=$(realpath "$qx")
commit=5ef8da369310182a9eaab72b9727082921432056
if [[ ! -d "$amont/.git" ]]; then
    git clone --no-checkout https://gitlab.com/qnx/projects/ros2-multi-imu-demo.git "$bac/amont"
    amont="$bac/amont"
fi
amont=$(realpath "$amont")
cd "$bac"
git -C "$amont" archive "$commit" src/common/rpi_gpio src/common/system/gpio | tar -xf -
lib="$bac/src/common/rpi_gpio"
gpio="$bac/src/common/system/gpio"
for revision in ba726a8 e46ad89; do
    mkdir "$revision"
    git -C "$qx" archive "$revision" | tar -xf - -C "$revision"
    qx_retour=0
    python3 "$revision/qx_probe.py" "$lib/rpi_gpio.c" > "$sorties/qx-probe-$revision.brut.log" 2>&1 || qx_retour=$?
    printf '%s\n' "$qx_retour" > "$sorties/qx-probe-$revision.code-retour"
done
python3 "$racine/preparer.py" "$lib/rpi_gpio.c"
source "${QNX_ENV:-/opt/qnx800/qnxsdp-env.sh}"
mkdir -p image/local/snippets
cd image
(
    set -x
    qcc -Vgcc_ntox86_64 -Wall -Wextra -I"$gpio" "$racine/gpio-essai.c" -o "$bac/gpio-essai"
    for variante in avant mutex-seul fd-seul apres; do
        qcc -Vgcc_ntox86_64 -I"$gpio" -c "$lib/rpi_gpio-$variante.c" -o "$bac/rpi_gpio-$variante.o"
        "$QNX_HOST/usr/bin/ntox86_64-ar" rcs "$bac/librpi_gpio-$variante.a" "$bac/rpi_gpio-$variante.o"
        qcc -Vgcc_ntox86_64 -Wall -Wextra -I"$lib" "$racine/deux-cycles.c" \
            "$bac/librpi_gpio-$variante.a" -o "$bac/test-$variante"
    done
    cat > local/snippets/ifs_files.custom <<FILES
[perms=0755] gpio-essai=$bac/gpio-essai
[perms=0755] test-avant=$bac/test-avant
[perms=0755] test-mutex-seul=$bac/test-mutex-seul
[perms=0755] test-fd-seul=$bac/test-fd-seul
[perms=0755] test-apres=$bac/test-apres
[perms=0755] cycles-qnx.sh=$racine/cycles-qnx.sh
FILES
    printf '/bin/sh /proc/boot/cycles-qnx.sh\n' > local/snippets/post_start.custom
    mkqnximage --type=qemu --arch=x86_64 --build
) 2>&1 | tee "$sorties/compilation.brut.log"
python3 "$racine/console.py" "$sorties" \
    qemu-system-x86_64 -smp 2 -cpu max -m 1G \
    -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
    -kernel output/ifs.bin -display none -serial stdio -monitor none -nic none
