# Reçus QNX 8

| Règle | Contrôle du témoin |
| --- | --- |
| QX001 | Aucun |
| QX002 | Aucun |
| QX003 | Aucun |
| QX004 | `read-access` pour `read` et `write-access` pour `write` |
| QX005 | Aucun |
| QX006 | Aucun |
| QX007 | Aucun |
| QX008 | Aucun |
| QX009 | Aucun |
| QX010 | Aucun |
| QX011 | Aucun |
| QX020 | Aucun |

Les deux contrôles QX004 testent le refus effectif sur cible. Le reçu conserve la
prédiction **FAIL** et le résultat observé **PASS** ou **FAIL**. Un autre mécanisme
de contrôle d'accès peut expliquer un **PASS**. Les constats QX004 informatifs
signalent un examen manuel et portent le statut « non vérifiable sur cible ».

`reply-bound` vérifie le nombre d'octets, tandis que QX009 compte les éléments de
l'IOV. Les huit contrôles hors QX004 restent dans le journal et dans le résumé
d'exécution.

## Utilisation

Depuis le dépôt, avec Python standard uniquement pour la commande hôte.

```sh
python3 qx_probe.py prove witness/receipt-fixtures/reference.c
python3 qx_probe.py prove witness/receipt-fixtures/reference.c --replay
python3 witness/receipt-fixtures/make-variants.py /tmp/qx-variantes
python3 qx_probe.py prove /tmp/qx-variantes/variant-01.c --replay
```

PROBE affiche les constats et les dix verdicts du témoin. Il écrit le SARIF dans
`qx-probe.sarif` par défaut. `--sarif` change cette sortie, `--receipts` change
la racine des archives, et `--device` indique le chemin du périphérique invité
(par défaut `/dev/qx-ref`). Sur un périphérique différent, le témoin garde ses
restrictions pour les contrôles réservés au cas de référence. PROBE attend un
gestionnaire autonome compilable en un seul fichier C.

Le mode cible utilise `QNX_HOST` et `QNX_TARGET` si définis, ou le SDK de
`/opt/qnx800`. Il compile avec `qcc`, fabrique une image jetable avec `mkifs`
et démarre QEMU x86_64 avec `-cpu max` sans réseau. Le compte qui lance
`qcc` doit avoir accès à son répertoire de licence en écriture. Si le SDK
est absent, PROBE passe automatiquement en rejeu. Une erreur de compilation
ou de démarrage arrête la commande.

Chaque archive associe le nom du fichier, le SHA-256 de ses octets et le
périphérique. Le fichier `current` indique l'empreinte du dernier journal brut.
Le rejeu contrôle cette empreinte, l'empreinte source émise par le témoin et le
contenu de chaque reçu recalculé depuis le journal et l'analyse. Il conserve
l'heure UTC du témoin et affiche `REJEU`. Un reçu ou un journal altéré, ou une
archive absente, donne un code 2. Un code 0 confirme que la preuve a été
produite ou vérifiée, y compris si le verdict du témoin est FAIL.

Un constat couvert contient son reçu dans `result.properties.targetReceipt`.
`run.properties.targetExecution` regroupe les dix observations et leur
provenance, y compris pour les variantes sans constat statique.
