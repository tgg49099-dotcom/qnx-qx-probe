#!/bin/sh
# Guest side of rejouer.sh.  The printed markers stay French to match the
# archived logs: fin = end, retour = exit code, essai = test,
# gestionnaire indisponible = manager unavailable.
uname -a
/proc/boot/gpio-essai &
manager=$!
if waitfor /dev/gpio/msg 10; then
    for variant in avant mutex-seul fd-seul apres; do
        echo "=== $variant ==="
        /proc/boot/test-"$variant"
        echo "retour=$?"
        echo "=== fin $variant ==="
    done
else
    echo "gestionnaire indisponible"
fi
kill "$manager"
wait "$manager" 2>/dev/null
echo '=== fin essai GPIO ==='
