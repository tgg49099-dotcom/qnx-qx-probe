# QX-PROBE

![tests](https://github.com/tgg49099-dotcom/qnx-qx-probe/actions/workflows/ci.yml/badge.svg)

QX-PROBE is a host-side linter for QNX 8.0 resource managers. It [flagged a missing access check](docs/BENCHMARK.md#4-the-measurement) in QNX's own `rpi-thermal` sample; QNX [merged the fix](https://gitlab.com/qnx/projects/rpi-thermal/-/merge_requests/2) on 3 December 2026, and the `qnx-ports` package [now builds from that commit](https://github.com/qnx-ports/aports/pull/916).

**Why it is hard:** the mistake compiles, links and boots. In our witness, on QNX 8.0.0 under QEMU, a manager without the check [served a read on a descriptor opened write-only](proofs/receipts/2897ddd463587130608456709bd865d1c92b4ea46c9062f1028a6382ff351938/9da5e6834c14c3dadf9d646736dec95f20d1b99d96e5c7c413e9e44a99b6a8f9/0000-QX004.json); with the check, [QNX returns -1, errno 9](proofs/receipts/34add9e386cfca3524cae0a321723a7abb604cddeeece91ac690a88f8b446164/43893cf694d0d2be9f73c466ea21fed855e0e2fbcabefb88382ecc12f7831580/serial.log).

![QX-PROBE prints WARN QX004 for rpi_thermal.c line 465. With the check, a QNX 8.0.0 guest under QEMU refuses a read on a write-only descriptor. Fix merged by QNX on 3 Dec 2026.](docs/hero.svg)

**[Try it in your browser](https://tgg49099-dotcom.github.io/qnx-qx-probe/)** · [Evidence](EVIDENCE.md) · [Rules](RULES.md) · [Codelab](docs/CODELAB.md)

## Try it in one minute (no SDK)

You need Git, Bash and Python 3.10 or newer ([CI](.github/workflows/ci.yml) is configured for 3.10 and 3.12). Nothing else to install.

```sh
git clone https://github.com/tgg49099-dotcom/qnx-qx-probe.git
cd qnx-qx-probe
./demo.sh
python3 -B -m unittest discover -s tests
```

On Windows, run `python scripts/judge-replay.py` in place of `./demo.sh`: it is the script that `demo.sh` starts.

`./demo.sh` replays archived evidence with [one script](scripts/judge-replay.py) and exits 0. These lines are copied from a real run (`[...]` marks lines left out). The archived benchmark line says ERROR; today's analyzer says WARN, as in the image above:

```text
QX-PROBE offline replay (archived QNX 8.0 evidence; no SDK, no network)
1. Upstream: line archived from the benchmark run of 14 November 2026 (today the analyzer prints WARN)
   ERROR QX004 rpi-thermal/rpi_thermal.c:465: resmgr_read() never calls iofunc_read_verify(): ...
   QNX merged the fix on 3 December 2026: https://gitlab.com/qnx/projects/rpi-thermal/-/merge_requests/2
[...]
3. Target verdict (archived receipt): QX004 variant-01.c:39 (generated witness variant), FAIL, x86-64/QEMU
   Without the check, the QNX 8.0.0 target served a read on a write-only descriptor (value=1, errno=0).
[...]
2 receipts verified, 0 tampered
[...]
```

The test command ends with `OK`. [EVIDENCE.md](EVIDENCE.md) traces each figure of the replay to its file and its command.

## For judges

| Official criterion | Evidence in this repository |
|---|---|
| Technological Implementation | [`proofs/`](proofs/): raw serial logs of QNX 8.0.0 guests · [witness fault matrix](docs/WITNESS-MATRIX.md) · [`tests/`](tests/) |
| Design | playground page (open [`docs/index.html`](docs/index.html) in a browser) · [pull-request action](action.yml) with [SARIF output](docs/CI.md) · [MCP server](docs/MCP.md) · [codelab](docs/CODELAB.md) |
| Potential Impact | [the fix merged by QNX](https://gitlab.com/qnx/projects/rpi-thermal/-/merge_requests/2) · [the package update](https://github.com/qnx-ports/aports/pull/916) · [benchmark on public QNX code](docs/BENCHMARK.md) |
| Innovation & AI Creativity | [AI drafts judged on the target](docs/AI-BENCH.md) · [why they failed](docs/AI-TRAPS.md) · [recorded agent session](docs/mcp-session/README.md) · [MCP tools](docs/MCP.md) · [AI-assisted rule review](docs/AI-ASSISTED-RULES.md) |
| Bonus: Best use of QNX-specific Technologies | [Where QNX is in this repository](#where-qnx-is-in-this-repository) |
| Bonus: Best Codelab / Tutorial | [docs/CODELAB.md](docs/CODELAB.md) |

## For AI agents (MCP)

- [`qx_probe_mcp.py`](qx_probe_mcp.py) is an MCP server over stdio: `python3 -I -B qx_probe_mcp.py --root ./examples` ([docs/MCP.md](docs/MCP.md)).
- It offers [three read-only tools](docs/MCP.md): `probe_source`, `probe_files` and `explain_rule`.
- `python3 scripts/mcp-selftest.py` prints each request and each response, then `MCP self-test OK`.
- A recorded agent session, with the C excerpt before and after: [docs/mcp-session/](docs/mcp-session/README.md).

### AI drafts, judged by the QNX target

- One model, 20 drafts, judged by `qcc` and then by a QNX 8.0.0 guest: [11 of 20 first drafts failed, and 1 of 20 after repair](docs/AI-BENCH.md).
- [9 of 9 compile failures share one diagnostic](docs/AI-TRAPS.md); `python3 -I -B bench/ai/traps.py` recounts it offline.
- What we do not claim: in the archived run, none of the analyzer's 115 findings explained a failure, and the current revision reports nothing on these drafts ([docs/AI-TRAPS.md](docs/AI-TRAPS.md)).
- The repairs also used compiler and serial diagnostics: the archive cannot attribute the drop to one feedback source ([EVIDENCE.md](EVIDENCE.md)).

## Where QNX is in this repository

| QNX technology | Source (file:line) | Archived output |
|---|---|---|
| Native message passing: `MsgSend()` with `_IO_READ` and `_IO_WRITE` headers | [`witness/checks.c:38`](witness/checks.c#L38), [`:47`](witness/checks.c#L47), [`:55`](witness/checks.c#L55), [`:57`](witness/checks.c#L57) | `PASS read-access (value=-1 errno=9)` and `PASS write-access (value=-1 errno=9)` in the [witness log](proofs/witness/x86_64-serial.log) |
| Combined messages: `_IO_COMBINE_FLAG` | [`witness/checks.c:142`](witness/checks.c#L142) | `PASS combine-order (value=0 errno=0)` in the [witness log](proofs/witness/x86_64-serial.log) |
| Extended message types: `_IO_XTYPE_OFFSET` | [`witness/checks.c:97`](witness/checks.c#L97) | `PASS positioned-eof (value=0 errno=0)` in the [witness log](proofs/witness/x86_64-serial.log) |
| Resource manager: `dispatch_create_channel()`, `iofunc_func_init()`, `resmgr_attach()`, `dispatch_block()` | [`witness/receipt-fixtures/reference.c:115`](witness/receipt-fixtures/reference.c#L115), [`:125`](witness/receipt-fixtures/reference.c#L125), [`:148`](witness/receipt-fixtures/reference.c#L148), [`:160`](witness/receipt-fixtures/reference.c#L160) | `QX_REF_READY 0` in [its serial log](proofs/receipts/34add9e386cfca3524cae0a321723a7abb604cddeeece91ac690a88f8b446164/43893cf694d0d2be9f73c466ea21fed855e0e2fbcabefb88382ecc12f7831580/serial.log) |
| `iofunc_read_verify()` | [`witness/receipt-fixtures/reference.c:41`](witness/receipt-fixtures/reference.c#L41); rule QX004 at [`qx_probe.py:932`](qx_probe.py#L932) | `"id":"read-access","verdict":"PASS"` with `"value":-1,"errno":9` in [the same serial log](proofs/receipts/34add9e386cfca3524cae0a321723a7abb604cddeeece91ac690a88f8b446164/43893cf694d0d2be9f73c466ea21fed855e0e2fbcabefb88382ecc12f7831580/serial.log) |
| `InterruptAttach()` against `InterruptAttachThread()` | [`examples/qnx80_interrupt_witness.c:37`](examples/qnx80_interrupt_witness.c#L37), [`:42`](examples/qnx80_interrupt_witness.c#L42) | `InterruptAttach irq=7 ret=-1 errno=22`, then `InterruptAttachThread irq=7 ret=1 errno=0`, in the [interrupt log](proofs/target-2026-12/2026-12-01T083932Z-x86_64-serial.log) |
| Minimal boot image built with `mkifs` | [`demo.sh:63`](demo.sh#L63), [`scripts/codelab-qemu.sh:62`](scripts/codelab-qemu.sh#L62) | `QNX localhost 8.0.0` in the [codelab log](proofs/codelab/0-serial.log) |
| `qcc -Vgcc_ntox86_64` and `mkqnximage` | [`demo.sh:40`](demo.sh#L40), [`proofs/gpio-reuse/rejouer.sh:47`](proofs/gpio-reuse/rejouer.sh#L47), [`:63`](proofs/gpio-reuse/rejouer.sh#L63) | `+ qcc -Vgcc_ntox86_64` and `+ mkqnximage --type=qemu --arch=x86_64 --build` in the [build log](proofs/gpio-reuse/rejeu-v3/compilation.brut.log) |

## The rules

| Code | What the linter reports | Level | Official QNX 8.0 source |
|---|---|---|---|
| QX001 | the registration has a NULL table or no visible dispatch table | WARN | `resmgr_attach()` |
| QX002 | a literal exceeds the SDK table capacity | ERROR for a directly declared table, WARN for an unresolved table | `iofunc_func_init()` |
| QX003 | a slot points at a function not found in the analysed files | INFO | `resmgr_io_funcs_t()` |
| QX004 | review a custom handler with no recognised verification call | WARN or INFO | `iofunc_read_verify()` |
| QX005 | the path mounted by `resmgr_attach()` is **relative** | WARN | `resmgr_attach()` |
| QX006 | no standard loop visible for a registration in `main` | INFO | `resmgr_block()` |
| QX007 | a blocking function is referenced without a visible dispatch handler | INFO | `resmgr_handler()` |
| QX009 | a reply exceeds a visible `nparts_max` value | WARN | `_RESMGR_NPARTS()` |
| QX010 | the slot count uses an unresolved expression | INFO | `iofunc_func_init()` |
| QX011 | an **automatic** dispatch table is never initialised | WARN | `iofunc_func_init()` |
| QX020 | review legacy interrupt calls during migration | INFO | [QNX SDP 8.0 migration guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html) |

Ten checks and one migration advisory (QX020), each with its QNX 8.0 documentation page in [RULES.md](RULES.md). The [on-target matrix](docs/RECEIPT.md) counts 12 rules because it still includes QX008, which was retired.

Run it on your sources with `python3 qx_probe.py src/*.c`. An ERROR gives exit 1, WARN and INFO leave exit 0, and exit 2 is an invocation or input error; `--format json` and `--format sarif` carry the same findings ([docs/CI.md](docs/CI.md)).

## Limits, measured

![QX004 on QNX 8.0.0 under QEMU: 3 confirmed, 0 false alarms, 24 correct silences and 1 miss over 28 variants. One of 12 matrix rules has an on-target check.](docs/target-matrix.svg)

- **Recall on real drivers is unknown.** One rule of 12 (QX004) has an on-target check, and over the whole matrix the preset threshold was not met ([EVIDENCE.md](EVIDENCE.md)).
- **QEMU x86-64 only, no physical board.** The corrected read comes from our control handler; the Raspberry Pi driver itself was outside that run ([proofs/corrected-control/](proofs/corrected-control/README.md)).
- **One defect the tool did not see.** Two archived revisions of QX-PROBE report 0 findings on a QNX GPIO client library whose second setup and cleanup cycle fails in one process; the failure was measured under QEMU ([proofs/gpio-reuse/](proofs/gpio-reuse/README.md)).
- **False positives.** An earlier version raised 9 false positives in 5 files of the 17-file benchmark; each fix has a test ([docs/BENCHMARK.md](docs/BENCHMARK.md#6-the-false-positives-the-benchmark-found-and-the-fixes)).
- **The benchmark replays only in part.** On 8 December 2026 one third-party repository was no longer public: 14 of 17 files can still be fetched, and the script then prints `VERDICT: NOT CHECKED` ([docs/BENCHMARK.md](docs/BENCHMARK.md#3-the-method)). The run of 14 November 2026 is [archived](tests/fixtures/benchmark/benchmark-output-20261114.txt).

## Build for QNX 8.0

`bash scripts/build_qcc.sh` needs the QNX SDP 8.0. Without `qcc` it [stops with exit code 2](scripts/build_qcc.sh) and simulates nothing. What was built and run for each example, and on which date, is in [docs/QNX8-PROOF.md](docs/QNX8-PROOF.md).

## Run the tests

```sh
python3 -B -m unittest discover -s tests   # the suite CI runs
bash scripts/run_tests.sh                  # the examples, then the test files one by one
```

[CI](.github/workflows/ci.yml) is configured to run the suite on Linux, macOS and Windows with Python 3.10 and 3.12.

## What is in the repository

```text
qx_probe.py, qx_prove.py    the linter (one file, standard library) and the receipt replay
qx_probe_mcp.py             the MCP server
RULES.md, EVIDENCE.md       each rule with its QNX 8.0 source; each figure with its command
docs/                       benchmark, AI pages, codelab, CI, MCP, QNX 8.0 proof, playground
examples/, witness/         C examples; the on-target witness and its reference manager
proofs/, bench/             raw serial logs and receipts; corpora, AI drafts, target matrix
scripts/, tests/            replay, build and check scripts; the test suite and its fixtures
demo.sh, demo/, action.yml  offline replay, local page, pull-request action
```

## Licence

Apache-2.0 ([LICENSE](LICENSE)). Third-party files and the note on the QNX documentation are listed in [NOTICE](NOTICE).

AI assistance: this project was written with the assistance of AI language models ([NOTICE](NOTICE), [who wrote what](docs/AI-ASSISTED-RULES.md#0-who-wrote-what)).

QNX is a trademark of BlackBerry Limited; QX-PROBE is not affiliated with BlackBerry.
