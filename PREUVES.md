# QNX · Preuves du parcours juge

Commandes à lancer à la racine du clone avec Python 3.11. Les observations QNX proviennent des captures archivées.

| Affirmation | Valeur | Commande | Pièce et révision |
|---|---|---|---|
| Constat QX004 sur le témoin de lecture | `variant-01.c:39`, FAIL, valeur 1, errno 0, QNX 8.0.0 x86-64/QEMU | `./demo.sh` | [Reçus x1](proofs/receipts/), archivés dans `dbb26a8` |
| Matrice cible du lot caché | 1 règle sur 12, QX004. Sur 28 variantes, matrice globale VP 3, FP 0, VN 8, FN 17, indéterminés 0, seuil global manqué. Pour QX004, VP 3, FP 0, VN 24, FN 1, indéterminés 0. | `./demo.sh` | [Résultats x2](bench/target_matrix/results.json), moteur `124e7e5`, capture du 2 décembre 2026 |
| Vérification des reçus x1 | 2 reçus vérifiés, 0 altéré. La CLI vérifie aussi le journal série associé à chacun. | `./demo.sh` | [Manifeste SHA-256](proofs/judge-receipts.sha256), introduit avec le parcours x5, et [reçus x1](proofs/receipts/) de `dbb26a8` |
| Résultat natif historique a9 | 11 échecs sur 20 au départ, 1 sur 20 après révisions | Commande a9 ci-dessous | [Verdicts](bench/ai/RESULTS.json), `0b3931f` |
| Fausse ERREUR par fichier public | 0 sur 40, IC de Wilson à 95 % de 0 à 8,8 %. Le même tirage historique comporte 3 faux INFO. | Commande tirage public ci-dessous | [Observations du tirage](bench/fresh/final-observations.json), `d5527c2` |
| Exemples CLI de la vidéo | Exemple de la documentation sans constat. Chemin relatif avec 1 WARN QX005 et code 0. | `python3 qx_probe.py examples/qnx80_resmgr_official_example.c; python3 qx_probe.py examples/qnx80_resmgr_relative_path.c; echo $?` | [Exemples](examples/), état du commit x5 |
| Lecture du témoin corrigé dans la vidéo | Lecture `O_RDONLY` de 5 octets, puis `O_WRONLY` avec retour −1, errno 9 | `rg '^O_([RW][DR]ONLY)' proofs/corrected-control/corrected-serial.log` | [Console brute](proofs/corrected-control/corrected-serial.log), `d5527c2` |

### Commande a9

```sh
python3 - <<'PY'
import json
with open("bench/ai/RESULTS.json") as source:
    cohort = json.load(source)["groups"]["codex"]
for key in ("first_failure", "after_failure"):
    row = cohort[key]
    print(key, f"{row['count']}/{row['n']}")
PY
```

La cohorte historique a reçu plusieurs formes de retour. L’archive ne permet pas d’attribuer la baisse à une source de retour en particulier.

### Commande tirage public

```sh
python3 - <<'PY'
import json
with open("bench/fresh/final-observations.json") as source:
    rows = json.load(source)
errors = sum(any(f["level"] == "ERROR" for f in row["findings"]) for row in rows)
info = sum(f["level"] == "INFO" for row in rows for f in row["findings"])
assert errors == 0  # Wilson pour zéro succès observé
upper = 1.96**2 / (len(rows) + 1.96**2)
print(f"{errors}/{len(rows)} ERROR ; IC Wilson 95 % 0–{upper:.1%} ; {info} INFO")
PY
```

### Récit thermique

- README, page a7, page locale et démo CLI ne contenaient aucune affirmation d’un avant/après mesuré sur le vrai pilote. La mention « Before/after measurements on QNX 8.0 are pending » a été remplacée dans `scripts/playground.html` et dans sa page générée `docs/index.html`.
- La démonstration et la matrice du parcours x5 concernent les témoins archivés. Le scénario vidéo existant identifie son plan de lecture comme un témoin corrigé sous QEMU.
