#!/bin/sh
uname -a
/proc/boot/gpio-essai &
gestionnaire=$!
if waitfor /dev/gpio/msg 10; then
    for variante in avant mutex-seul fd-seul apres; do
        echo "=== $variante ==="
        /proc/boot/test-"$variante"
        echo "retour=$?"
        echo "=== fin $variante ==="
    done
else
    echo "gestionnaire indisponible"
fi
kill "$gestionnaire"
wait "$gestionnaire" 2>/dev/null
echo '=== fin essai GPIO ==='
