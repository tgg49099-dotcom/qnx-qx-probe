# QX-PROBE

QX-PROBE flags deviations from the documented QNX 8.0 resource-manager protocol in C before you boot the target.

## Judge walkthrough

![Held-out QNX 8 target matrix](docs/MATRICE-CIBLE.svg)

Run `./demo.sh` from the clone with Python 3.11 for an offline REPLAY. No SDK needed.

| Claim | Command | Evidence |
|---|---|---|
| QX004 read finding on the archived witness | `./demo.sh` | [Receipt and serial archive](proofs/receipts/) |
| QX004 is the only rule checked on target in the 12-rule matrix | `./demo.sh` | [Archived matrix](bench/target_matrix/results.json) |
| The two archived x1 receipts and their serial logs match their SHA-256 digests | `./demo.sh` | [Receipt manifest](proofs/judge-receipts.sha256) |

[Open the browser playground and Receipts tab](docs/index.html) · [Verify the figures](PREUVES.md)

| Route | Start here |
|---|---|
| Local judge page | Run `python3 -B demo/serve.py`, then open [the local judge page](http://127.0.0.1:8765/). |
| CLI examples | Run `python3 qx_probe.py --demo` for the faulty handler, corrected handler, documentation example and archived serial output. |
| Live interrupt witness | Run `./demo.sh --live` with QNX SDP 8.0 and QEMU. |

## For judges

Historical native a9 result: 11 of 20 initial drafts failed on QNX, then 1 of 20 after revisions. In the archived public-file sample, 0 of 40 files had a false ERROR (95% Wilson interval: 0–8.8%). [Evidence and revisions](PREUVES.md)

| Criterion | Evidence | Repository file |
|---|---|---|
| Technological Implementation | Golden, regression and output-format tests run without the SDK. | [.github/workflows/ci.yml](.github/workflows/ci.yml) |
| Design | The local page puts editable examples and dated target output together. | [demo/index.html](demo/index.html) |
| Potential Impact | A pinned public corpus shows where the checker finds a missing documented read check. | [docs/BENCHMARK.md](docs/BENCHMARK.md) |
| Innovation & AI Creativity | The AI-assisted rule review records where corpus evidence overturned initial assumptions. | [docs/AI-ASSISTED-RULES.md](docs/AI-ASSISTED-RULES.md) |
| Bonus QNX-specific | The serial capture records both interrupt API return values on the x86-64 target. | [Dated serial capture](proofs/target-2026-12/2026-12-01T083932Z-x86_64-serial.log) |
| Bonus Codelab | A hands-on exercise walks through a resource manager and its diagnostics. | [docs/CODELAB.md](docs/CODELAB.md) |

| Build detail | Configuration |
|---|---|
| QNX version | QNX SDP 8.0 and QNX OS 8.0. [Build and target evidence](docs/QNX8-PROOF.md) |
| Target | QEMU x86-64 using a serial console. [Live demo](demo.sh) |
| Toolchain | Python standard library for PROBE and `qcc -Vgcc_ntox86_64` for the live witness. [Live demo](demo.sh) |

At commit `4ba4fdc`, the `rpi-thermal` read handler omits `iofunc_read_verify()`. QX004 flags this source finding. The [upstream issue](https://gitlab.com/qnx/projects/rpi-thermal/-/issues/1) records it. The [corrected control](proofs/corrected-control/README.md) is a separate QNX 8.0.0 x86-64 QEMU witness.

[Rule reference](RULES.md) · [CI and SARIF](docs/CI.md) · [Archived target evidence](proofs/target-2026-12/README.md)

```console
$ python3 qx_probe.py tests/fixtures/qnx80_resmgr_qx004_no_gate.c
WARN  QX004  tests/fixtures/qnx80_resmgr_qx004_no_gate.c:52: qx_read() never calls iofunc_read_verify() directly or through a recognised helper; review access validation
```

The Python CLI also supports `--format json` and `--format sarif`.

## Scope

PROBE reviews the source text supplied to it. Supply the related translation
units together. A compiler, linker and target test cover additional behaviour.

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

QX020 flags a gap between legacy interrupt code and the QNX 8.0 documentation and advises migration to `InterruptAttachThread()`. QNX 8.0 no longer supports interrupt service routines (ISRs). On 30 November 2026, a call to `InterruptAttach()` compiled and linked with QNX SDP 8.0 qcc for aarch64le. [QNX SDP 8.0 migration guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html)

See the [Raspberry Pi driver capture](media/devpost/gallery-qx020.png) and the [command and raw output](medias/QX020-EVIDENCE.md).

**ERROR** means strong evidence of a source contract mismatch and yields
exit 1. **WARN** asks for review and **INFO** offers advice. Both leave the
scan at exit 0. Exit 2 reports an invocation or input error.

### Reading the output

Each finding is one line: `LEVEL  CODE  file:line: message`. The messages
themselves are in English, and so is the summary line:

```console
RESULT: 0 finding(s), 0 ERROR, 0 WARN, 0 INFO
```

For a CI chain, `--format json` and `--format sarif` (SARIF 2.1.0, read by
GitHub code scanning, GitLab and the SARIF viewers of the IDEs) give the
same findings with the same exit code, each with the line of the source file
it is about. See **[docs/CI.md](docs/CI.md)**.

### What was corrected in this version

Seven rules (QX001, QX002, QX003, QX004, QX006, QX007, QX011) had a known
defect that contradicted the official documentation. They are now corrected,
and each correction is covered by a test that **fails on the previous code**
and **passes on the current one** — a rule that was simply deleted would
prove nothing. The rule-by-rule description is in
**[RULES.md](RULES.md)**, section "What was corrected in this version, and
how it is proved".

The last three of them were found by running the tool on **17 real resource
managers written by other people** — seven of them published by QNX or
BlackBerry themselves — and by reading every finding by hand. The corpus,
the measurement and the five defects of the tool it exposed — nine false
positives in five files — are in
**[docs/BENCHMARK.md](docs/BENCHMARK.md)**.

## What is in the repository

```
.gitignore                                   what git ignores (build artefacts, Python caches)
LICENSE                                      Apache-2.0, the full text
NOTICE                                       attribution of the third-party code and the AI notice
PROGRESSION.md                               the map of this repository, and the dated log of its progress
README.md                                    this file
RULES.md                                     each rule + its official QNX 8.0 source
pyproject.toml                               optional packaging: `pip install .` gives the `qx-probe` command
qx_probe.py                                  the linter (one file, no dependency)
docs/AI-ASSISTED-RULES.md                    how the eleven rules were written, and how each one was proved
docs/BENCHMARK.md                            the benchmark: QX-PROBE on 17 real QNX resource managers
docs/CI.md                                   JSON and SARIF output, and a GitHub Actions example
docs/CODELAB.md                              the hands-on tutorial (Python replay or QNX 8.0 in QEMU)
docs/QNX8-PROOF.md                          the QNX 8.0 proof, line by line: the claim, the exact command, the real output, the file that carries it
docs/README.md                               what the files under docs/ are
docs/SUBMISSION-EN.md                        the DevPost submission text, field by field
docs/YOUTUBE-VIDEO.md                        the YouTube upload package (title, description, file, thumbnail, steps)
examples/blackberry_eventfd_mgr.c            BlackBerry's public resource manager (Apache-2.0)
examples/qnx80_resmgr_minimal.c              canonical resource manager (written for this repository)
examples/qnx80_resmgr_official_example.c     the official example of the QNX 8.0 documentation
examples/qnx80_resmgr_readonly.c             read-only, mounted outside /dev/
examples/qnx80_resmgr_relative_path.c        triggers exactly one QX005 warning
examples/qnx80_interrupt_migration.c          triggers one QX020 migration advisory
examples/sys/eventfd.h                       the header of the example above (Apache-2.0)
media/qx-demo-thumbnail.png                  the thumbnail of the video (PNG, 1280x720)
media/qx-probe-validation.mp4             demonstration video
scripts/benchmark-corpus.py                  runs the linter on a pinned corpus of 17 real QNX resource managers
scripts/build_qcc.sh                         QNX 8.0 build (requires the SDP 8.0)
scripts/check_qnx_elf.py                     reads the ELF header: is a built file really a QNX 8.0 executable?
scripts/qnx8-proof.sh                        the QNX 8.0 proof in one command: build, ELF check and linter
scripts/run_tests.sh                         runs the test suite
tests/fixtures/qnx80_resmgr_qx004_no_gate.c  the sabotaged file used by the tests and the video
tests/test_qx_probe.py                       32 tests: protocol and migration checks
tests/test_output_formats.py                 14 tests: line numbers, JSON and SARIF output, no QX003 on NULL
tests/test_build_qcc.py                      4 tests: the qcc variant and target of scripts/build_qcc.sh (fake qcc)
tests/test_robustness.py                     8 tests: 20 variants of the official example in ordinary C styles (#if 0, '}' literal, gate two helpers deep, = &handler, table pointer, set-up function, gate macro, delegation to iofunc_*_default())
tests/test_qnx_target.py                     8 tests: ELF validation and SDP environment setup
tests/test_multifile.py                      19 tests: a resource manager split over several files read as one program, the command line (--help, unknown option, missing file) without a traceback
video/SCENARIO.md                            the video demonstration scenario
```

## The hands-on codelab

[Build a resource manager and change it seven ways](docs/CODELAB.md).
Replay the recorded QNX SDP 8.0 evidence with Python or run the same
cases live under QEMU with the SDK.

## Run the tests

```console
$ bash scripts/run_tests.sh
```

The suite checks both sides of the contract: valid cases must produce **no**
actionable finding, and broken cases must produce the expected finding. A
rule that was simply deleted proves nothing.

## Build for QNX 8.0

```console
$ bash scripts/build_qcc.sh
```

This script uses `qcc` from the SDP 8.0, so it is **not runnable without the
SDK**. It stops with an explicit message if `qcc` is absent, and it never
invents a compiler output.

**The compilation is MEASURED.** The SDP 8.0 was installed on 24 November
2026 (the free non-commercial *QNX Everywhere* licence): the three examples
compile with the real `qcc -Vgcc_ntox86_64`, and the binaries are read back
as QNX 8.0 ELF executables.  Before that licence existed, this repository
said so everywhere — and it still says it, in the block below, on every
machine: **no compiler output is ever simulated.**

**One command:**

```console
$ bash scripts/qnx8-proof.sh
```

The script loads the SDP environment, builds the three examples, checks their ELF
headers and runs the linter. The separate target measurement from 25 November
2026 is recorded in [the QNX 8.0 proof](docs/QNX8-PROOF.md).

## Why this tool counts as QNX 8.0 evidence

The contest rules say exactly what a host tool may offer. Line 149 of the
copy of the rules that we saved and compared word by word on 12 November 2026
(the rules were fetched from <https://qnx.devpost.com/rules>, HTTP 200) reads:

> Evidence of QNX use: Your submission must explain how the project uses or
> supports QNX. Evidence may include QNX-specific source code or APIs; QNX
> libraries, headers, buildfiles, toolchains, system images, or configuration
> files in the repository; a demonstration running on QNX 8.0; or, for
> host-based developer tools, output or functionality specifically intended to
> build, analyze, test, deploy, debug, or manage software for QNX 8.0. This
> list is illustrative, not exhaustive. POSIX-compatible code, interpreted
> languages, ports of existing software, and tools that run on another
> operating system remain eligible when the submission clearly demonstrates a
> meaningful connection to QNX. Entrants should identify the relevant files,
> functions, output, or demonstration in their submission description so that
> reviewers can verify the QNX connection.

This repository answers that passage with the following evidence, each of them named
where a reviewer can open it, and each of them re-playable:

* **the ten active protocol checks and the migration advisory** — one line each in the table above, every one of them
  backed by an official BlackBerry QNX SDP 8.0 documentation page, with the
  quotation and the URL in **[RULES.md](RULES.md)**;
* **the benchmark on public QNX 8.0 code** — the linter is run on **17 real
  resource managers**, **seven of them published by QNX or BlackBerry
  themselves**, every file pinned to the exact commit that was read, with
  historical findings recorded on earlier revisions (see
  **[docs/BENCHMARK.md](docs/BENCHMARK.md)**);
* **the QNX connection in the rules themselves** — they are not about generic
  C, they are about the QNX 8.0 resource-manager protocol
  (`resmgr_attach()`, `iofunc_read_verify()`, `iofunc_func_init()`,
  `_RESMGR_NPARTS()`), and the code they analyse is QNX 8.0 resource-manager
  code (`examples/`, and the seventeen files of the benchmark).

What this repository claims, and measures: the **compilation** of the three
examples with the real `qcc -Vgcc_ntox86_64` of the SDP 8.0 (**24 November
2026**), and their **run on a live QNX 8.0 target** — the QEMU image of the
SDP 8.0 — where each resource manager attached its path in the QNX pathname
space (**25 November 2026**).  Both are proved, command by command, in
**[docs/QNX8-PROOF.md](docs/QNX8-PROOF.md)**.  `scripts/build_qcc.sh`
stops with an explicit message and the exit code 2 when `qcc` is absent, and
**no compiler output is simulated anywhere in this repository**.

## The demonstration video

The [local video](media/qx-probe-validation.mp4) shows the CLI severity
contract, the [corrected QEMU control](proofs/corrected-control/README.md)
and the [frozen draw of public files](bench/fresh/README.md).
The [shot plan](video/SCENARIO.md) identifies the evidence shown.

## Licence

QX-PROBE code: Apache-2.0 (see `LICENSE`).
The example `examples/blackberry_eventfd_mgr.c` and the header
`examples/sys/eventfd.h` come from BlackBerry's public `shim-demo`
repository and are under Apache-2.0; the full licence header is kept at the
top of each file and the notice is in `NOTICE`.

AI assistance: this project was written with the assistance of a language
model. The official QNX 8.0 documentation and BlackBerry's public reference
code are the only factual sources cited.
