# Essai GPIO sous QNX 8.0

Périmètre limité aux deux cycles et aux deux changements demandés.

## Construction et périmètre

Le dépôt public a été cloné sans checkout. Le rejeu extrait la bibliothèque et ses en-têtes GPIO du commit `5ef8da369310182a9eaab72b9727082921432056`. Le premier exécutable reprend le fichier d'origine, le deuxième ajoute uniquement `PTHREAD_MUTEX_INITIALIZER`, le troisième ajoute aussi `gpio_fd = -1` dans la branche où `close()` a réussi, avant de relâcher le mutex.

Le serveur répond sur `/dev/gpio/msg` à la commande `SET_SELECT` qui configure la broche 17 en sortie. Chaque variante exécute deux couples appelant `rpi_gpio_setup()` puis `rpi_gpio_cleanup()` dans le même processus. Le serveur et le client utilisent les appels QNX réels.

## Commande de rejeu

```bash
cd /work/preuve-gpio-qnx
./rejouer.sh
```

Le script lance `qcc -Vgcc_ntox86_64`, assemble une bibliothèque statique par variante, puis lance `mkqnximage --type=qemu --arch=x86_64 --build` et QEMU en série avec `-nic none`. Le dossier de construction et les images temporaires sont créés sous `/tmp`. `GPIO_AMONT` peut désigner un clone local existant, `QX_DEPOT` le clone de QX-PROBE et `QNX_ENV` le script d'environnement du kit. Le premier argument permet d'écrire les journaux dans un autre dossier.

Commande QEMU utilisée depuis le dossier temporaire de l'image :

```bash
qemu-system-x86_64 -smp 2 -cpu max -m 1G \
  -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
  -kernel output/ifs.bin -display none -serial stdio -monitor none -nic none
```

Le script `cycles-qnx.sh` est lancé par le démarrage de l'invité. `console.py` conserve le flux série et termine QEMU au marqueur de fin. L'image de référence sous `/work/tmp/qnximg/` a servi de modèle pour les options de démarrage. L'image utilisée pour la mesure a été générée avec les exécutables d'essai.

## QX-PROBE

Exécution de `python3 qx_probe.py gpio-essai.c` avec le fichier Python extrait du commit `ba726a8987a9b95e2dc55389de471be0a3d8156d`. Code de retour consigné dans `qx-probe.code-retour`, sortie brute dans `qx-probe.brut.log`.

```text

RESULT: 0 finding(s), 0 ERROR, 0 WARN, 0 INFO
```

Code de retour de QX-PROBE : `0`.

## Mesures sur la cible

La console série identifie la cible comme `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`. Émulateur utilisé : QEMU 7.2.22.

| Variante | Cycle 1 (setup, cleanup) | Cycle 2 (setup, cleanup) | Code de retour du client |
| --- | --- | --- | --- |
| Avant | `0, 0` | `-2, -5` | `1` |
| Initialiseur du mutex seul | `0, 0` | `-2, -5` | `1` |
| Après les deux changements | `0, 0` | `0, 0` | `0` |

Initialiseur du mutex seul : **aucun effet mesuré**. Pour les deux premières variantes, le second cycle affiche `Bad file descriptor` sur `MsgSend` et sur `close`. Avec la remise du descripteur à `-1` après la fermeture, le gestionnaire confirme une commande `SET_SELECT` à chacun des deux cycles.

Les blocs série d'origine sont dans `avant.brut.log`, `mutex-seul.brut.log` et `apres.brut.log`. `qemu.brut.log` contient aussi le démarrage et le marqueur de fin. Les commandes de construction développées par Bash et leurs sorties figurent dans `compilation.brut.log`.

## Limites

L'essai porte sur QNX 8.0 x86_64 émulé et un gestionnaire réduit à une configuration de broche. Il couvre deux cycles séquentiels par processus, les appels QNX de messagerie et le cas d'une première fermeture réussie. Le GPIO physique Raspberry Pi, les appels concurrents et les autres opérations GPIO sont hors périmètre. La mesure du mutex compare les résultats de ces cycles.

Le rejeu avec les sources finales a confirmé tous les codes de retour et les trois blocs série. Les journaux livrés proviennent de ce rejeu.
