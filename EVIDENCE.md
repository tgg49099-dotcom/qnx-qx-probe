# QNX · Evidence for the judge walkthrough

Run the commands at the root of the clone, with Python 3.10 or newer. The QNX observations come from archived captures.

| Claim | Value | Command | Evidence and revision |
|---|---|---|---|
| QX004 finding on the read witness | `variant-01.c:39`, FAIL, value 1, errno 0, QNX 8.0.0 x86-64/QEMU | `./demo.sh` | [Receipts](proofs/receipts/), archived in `dbb26a8` |
| Target matrix on the held-out variants | Held-out variants are variants not used to write the rules. 1 rule of 12 has an on-target check: QX004. Over the 28 held-out variants, whole matrix: 3 confirmed (true positives), 0 false alarms (false positives), 8 correct silences (true negatives), 17 misses (false negatives), 0 undetermined; the preset overall threshold was not met. For QX004: 3 confirmed, 0 false alarms, 24 correct silences, 1 miss, 0 undetermined. | `./demo.sh` | [Results](bench/target_matrix/results.json), engine `124e7e5`, capture of 2 December 2026 |
| Receipt check | 2 receipts verified, 0 tampered. The command also checks the serial log attached to each receipt. | `./demo.sh` | [SHA-256 manifest](proofs/judge-receipts.sha256), added with the judge walkthrough in `e46ad89`, and [receipts](proofs/receipts/) of `dbb26a8` |
| AI drafts on QNX: build, then on-target test (archived run) | 11 of 20 first drafts failed: 9 at the QNX build, 2 at the on-target test. After revisions, 1 of 20 failed. | AI drafts command below | [Verdicts](bench/ai/RESULTS.json), `0b3931f` |
| False ERROR per public file | 0 of 40, 95% Wilson interval from 0 to 8.8%. The same archived draw has 3 false INFO. | Public draw command below | [Draw observations](bench/fresh/final-observations.json), `d5527c2` |
| CLI examples | The control example has no finding. The relative-path example has 1 WARN QX005 and exit code 0. | `python3 qx_probe.py examples/qnx80_resmgr_official_example.c; python3 qx_probe.py examples/qnx80_resmgr_relative_path.c; echo $?` | [Examples](examples/), current revision |
| Read on the corrected control | `O_RDONLY` read of 5 bytes, then `O_WRONLY` read returns −1 with errno 9 | `grep -a '^O_[RW][DR]ONLY' proofs/corrected-control/corrected-serial.log` | [Raw console](proofs/corrected-control/corrected-serial.log), `d5527c2` |

The target-matrix [results](bench/target_matrix/results.json) are archived as captured and keep a few French keys: `split: "cach&eacute;"` and the `cach&eacute;` block = held-out, `Tous contr&ocirc;les` = all checks (whole matrix), `signale tout` = flags everything (always-positive baseline), `ne signale rien` = flags nothing (always-negative baseline).

See also:

- [Witness matrix](docs/WITNESS-MATRIX.md): the on-target witness checks, one by one, replayable offline.
- [AI traps](docs/AI-TRAPS.md): why the AI drafts failed on the QNX target.

### AI drafts command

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

The archived cohort received several kinds of feedback. The archive cannot attribute the drop to one feedback source in particular.

### Public draw command

```sh
python3 - <<'PY'
import json
with open("bench/fresh/final-observations.json") as source:
    rows = json.load(source)
errors = sum(any(f["level"] == "ERROR" for f in row["findings"]) for row in rows)
info = sum(f["level"] == "INFO" for row in rows for f in row["findings"])
assert errors == 0  # Wilson upper bound when zero events are observed
upper = 1.96**2 / (len(rows) + 1.96**2)
print(f"{errors}/{len(rows)} ERROR; 95% Wilson interval 0–{upper:.1%}; {info} INFO")
PY
```

### Thermal driver wording

- The README, the browser playground, the local page and the CLI demo made no claim of a before/after measured on the real driver. The sentence "Before/after measurements on QNX 8.0 are pending" was replaced in `scripts/playground.html` and in the page generated from it, `docs/index.html`.
- The demo and the matrix of the judge walkthrough concern the archived witnesses. The corrected read comes from a [control handler under QEMU](proofs/corrected-control/README.md); the Raspberry Pi driver itself was outside that run.
