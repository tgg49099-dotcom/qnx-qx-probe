# QNX x1 · Reçu cible · 02/12/2026

**Livré.** `python3 qx_probe.py prove <fichier.c> [--replay]` relie l’analyse de
PROBE aux verdicts du témoin sur QNX 8.0.0. Le témoin imprime la version du
système, l’heure UTC et l’empreinte de la source. PROBE archive le journal série
brut et attache chaque reçu couvert au résultat SARIF. Le rejeu contrôle les
empreintes, compare les reçus à ceux recalculés depuis le journal et affiche
`REJEU`. [Table et commandes](docs/RECU.md).

**Couverture : 1 règle sur 12.** QX004 correspond à deux contrôles distincts,
`read-access` et `write-access`. Sur QEMU x86_64, la référence donne **0 constat
et 10 PASS**. Chacune des dix variantes donne **9 PASS et le FAIL attendu**.
Les deux variantes QX004 ont chacune un reçu JSON rouge. Les huit autres échecs
restent visibles dans le résumé SARIF de l’exécution et dans le journal brut.
Ils n’ont pas de constat correspondant dans PROBE. Au total, onze captures
natives et deux reçus par constat sont versionnés dans `proofs/receipts/`.

## Mesures

Temps réel pour la commande complète sur le cas de référence, en secondes.
Trois démarrages indépendants avec SDK et trois rejeux de la capture archivée avec le SDK masqué.
Le temps SDK inclut la compilation, la construction de l’image, le démarrage,
les contrôles et les écritures. Chaque passe SDK utilise une racine d’archive
neuve.

| Passe | SDK | Rejeu |
| --- | ---: | ---: |
| 1 | 5,7585 | 0,2048 |
| 2 | 6,3095 | 0,2099 |
| 3 | 13,3882 | 0,2625 |
| Médiane | **6,3095** | **0,2099** |

La variante lecture a aussi basculé automatiquement en rejeu en **0,2770 s**
avec le SDK masqué et sans `--replay`. Les 29 sorties SARIF contrôlées passent
le schéma 2.1.0, formats inclus. Sur une copie du commit, **98 tests passent**,
dont **10 nouveaux tests**. Les essais de modification du reçu, du journal et
de la source ont donné un code non nul.

## Écarts et limites

- Le premier lancement a rejeté le champ machine, qui vaut `x86pc` dans
  `uname()` sur cette cible. Le parseur accepte cette valeur, puis les onze
  cas ont été exécutés à nouveau. L’image est construite avec `mkifs` dans
  un dossier temporaire dédié.
- Quatre tests de simulation de qcc échouent lorsque leurs exécutables
  temporaires sont créés sous `/tmp`, monté `noexec`. Les 98 tests suivis
  passent avec `TMPDIR=/work/tmp`.
- Le test a4 non suivi `tests/test_witness_matrix.py` échoue aussi sur le
  commit de départ. Le journal a4 ne contient pas l’identification QNX
  attendue. La nouvelle matrice utilise ses propres captures.
- Les onze autres règles restent sans contrôle cible correspondant. Étendre
  cette couverture exige de nouveaux contrôles et des cas associés.

Commit local de l’implémentation et des preuves
`dbb26a8b6b1dd4b5f70f3d67a5f1dd4c2f95d1d1`, créé avec l’identité Git locale
ponctuelle `Codex <codex@localhost>`. Aucun geste demandé à Tgg.
