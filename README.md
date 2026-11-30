# QX-PROBE — a static checker for the QNX 8.0 resource-manager protocol

**The bug it catches.** In a QNX 8.0 resource manager, a `read` handler
that never calls `iofunc_read_verify()` serves data to a client that opened
the device **for writing only**. The compiler says nothing and the tests
pass. QX-PROBE found exactly that in **QNX's own public code**
([rpi-thermal](https://gitlab.com/qnx/projects/rpi-thermal), commit
`4ba4fdc`, the file read from its public repository, nothing run):

```console
ERROR QX004 rpi-thermal/rpi_thermal.c:465: resmgr_read() never calls iofunc_read_verify(): the access gate is missing
```

That file is one of **17 real resource managers written by other people**
(seven of them by QNX or BlackBerry) in the benchmark: **one true positive,
no false positive** on the current version
([docs/BENCHMARK.md](docs/BENCHMARK.md), section 5 says what it does and
does not mean).

**Watch it:** [the demonstration video on YouTube](https://youtu.be/KV9WrWV5h7k)
(1 min 30). **Try it in three commands**, with Python 3 only — no QNX SDK,
no board, nothing to install:

```console
$ git clone https://github.com/tgg49099-dotcom/qnx-qx-probe && cd qnx-qx-probe
$ python3 -I qx_probe.py tests/fixtures/qnx80_resmgr_qx004_no_gate.c   # 1 ERROR, exit code 1
$ python3 -I qx_probe.py examples/qnx80_resmgr_official_example.c      # 0 ERROR, 0 WARN, exit code 0
```

[Rule reference](RULES.md) · [QNX 8.0 build and target evidence](docs/QNX8-PROOF.md) · [Benchmark](docs/BENCHMARK.md)

---

QX-PROBE reads C code and reports the **resource-manager bugs you cannot
afford** in a QNX 8.0 driver: a read handler that never calls
`iofunc_read_verify()`, a message loop that blocks without dispatching, a
reply that returns more parts than the IOV holds.

It is a **host** tool: it runs on Linux, macOS or Windows, it has **no
dependency** and it asks for **neither a QNX SDK nor a QNX board**. That is
what makes it usable in a continuous-integration chain, or for a jury that
has no hardware.

```console
$ python3 -I qx_probe.py tests/fixtures/qnx80_resmgr_qx004_no_gate.c
ERROR QX004  tests/fixtures/qnx80_resmgr_qx004_no_gate.c:52: qx_read() never calls iofunc_read_verify(): the access gate is missing
...
RESULT: 6 finding(s), 1 ERROR, 0 WARN
```

Nothing has to be installed to use it. If you prefer a command of its own,
`pip install .` reads `pyproject.toml` and gives you the `qx-probe` entry
point — the same tool, the same exit codes. Recent Debian, Ubuntu and
Homebrew Pythons refuse a bare `pip install` outside a virtual environment
(PEP 668, "externally-managed-environment"), so create one first (on
Windows: `py -m venv .venv` then `.venv\Scripts\activate`):

```console
$ python3 -m venv .venv
$ . .venv/bin/activate
$ pip install .
$ qx-probe tests/fixtures/qnx80_resmgr_qx004_no_gate.c
ERROR QX004  tests/fixtures/qnx80_resmgr_qx004_no_gate.c:52: qx_read() never calls iofunc_read_verify(): the access gate is missing
...
RESULT: 6 finding(s), 1 ERROR, 0 WARN
```

Every finding points at a line (`file:line:`, the gcc format), so a click in
VS Code, in the Eclipse-based QNX Momentics IDE or in a CI log opens the
source line. On the official QNX example, the same command reports nothing
actionable (`0 ERROR, 0 WARN`, exit code 0).

The three things the contest rules ask a submission to state:

| | |
|---|---|
| **QNX version** | **QNX SDP 8.0** — every rule is backed by a page of the BlackBerry QNX SDP 8.0 C Library Reference (14 pages, 36 quotations, re-read on 12 and 14 November 2026 and re-verified on 17 November 2026) |
| **Target** | the tool itself is a **host** tool (Linux, macOS, Windows); the C examples target **QNX 8.0 on QEMU x86_64** (`qcc -Vgcc_ntox86_64`) |
| **Toolchain** | **Python 3, standard library only**, for the tool; **`qcc` from the SDP 8.0**, for the C examples — whose compilation is **MEASURED** since 24 November 2026 (the free non-commercial *QNX Everywhere* licence): the three examples compile with `qcc -Vgcc_ntox86_64`, and the binaries are QNX 8.0 ELF executables |

## The golden rule: zero false positives

QNX 8.0 is a real-time operating system. The reference code of resource
managers is public and written by the vendor itself. **A rule that reports
canonical code by mistake is worse than a missing rule**: it would lose the
contest at the judge's first look.

Concretely, the linter **never** reports:

* a mount point outside `/dev/` — `resmgr_attach()` "puts the path into the
  general pathname space";
* a read-only resource manager (no `io_funcs.write`) — every slot of
  `resmgr_io_funcs_t` has a documented POSIX default;
* the `resmgr_block()` / `resmgr_handler()` idiom — it is the canonical
  example in the QNX 8.0 documentation;
* an `iofunc_func_init()` called with the `_RESMGR_IO_NFUNCS` /
  `_RESMGR_CONNECT_NFUNCS` macros — that is the normal case;
* **the official example of the documentation** — `examples/qnx80_resmgr_official_example.c`
  reproduces the `iofunc_func_init()` example of QNX SDP 8.0 and produces no
  actionable finding; its one change is `.read` for the page's `.io_read`,
  which the real qcc 8.0 rejects ("has no member named 'io_read'");
* a handler defined in another translation unit — a single file cannot prove
  that a symbol is missing.

The official QNX SDP 8.0 sources are in [RULES.md](RULES.md).

## The rules

| Code | What the linter reports | Level | Official QNX 8.0 source |
|---|---|---|---|
| QX001 | the file uses the resmgr API but wires no dispatch table (or attaches a NULL one) | ERROR | `resmgr_attach()` |
| QX002 | `iofunc_func_init()` is asked to fill more entries than the table holds | ERROR | `iofunc_func_init()` |
| QX003 | a slot points at a function not found in the analysed files | INFO | `resmgr_io_funcs_t()` |
| QX004 | a `read`/`write` handler does not call `iofunc_*_verify()` | ERROR | `iofunc_read_verify()` |
| QX005 | the path mounted by `resmgr_attach()` is **relative** | WARN | `resmgr_attach()` |
| QX006 | no message loop **in this file** (`dispatch_block()`/`resmgr_block()`) | WARN | `resmgr_block()` |
| QX007 | the loop blocks but no handler is called **in this file** | WARN | `resmgr_handler()` |
| QX008 | an `io_funcs` slot is not wired (the POSIX default applies) | INFO | `resmgr_io_funcs_t()` |
| QX009 | the reply returns more parts than `attr.nparts_max` allows | ERROR | `_RESMGR_NPARTS()` |
| QX010 | the number of slots of `iofunc_func_init()` is a macro | INFO | `iofunc_func_init()` |
| QX011 | an **automatic** dispatch table is never initialised | WARN | `iofunc_func_init()` |
| QX020 | review legacy interrupt calls during migration | INFO | [QNX SDP 8.0 migration guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html) |

QX020 flags a gap between legacy interrupt code and the QNX 8.0 documentation and advises migration to `InterruptAttachThread()`. QNX 8.0 no longer supports interrupt service routines (ISRs). On 30 November 2026, a call to `InterruptAttach()` compiled and linked with QNX SDP 8.0 qcc for aarch64le. [QNX SDP 8.0 migration guide](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html)

See the [Raspberry Pi driver capture](media/devpost/gallery-qx020.png) and the [command and raw output](medias/PREUVES-QX020.md).

Exit code: `0` if there is no actionable finding, `1` if there is at least
one `ERROR` or `WARN`, `2` if the call is malformed. `INFO` findings never
change the exit code: they describe the state of the resource manager, they
do not condemn it.

### Reading the output

Each finding is one line: `LEVEL  CODE  file:line: message`. The messages
themselves are in English, and so is the summary line:

```console
RESULT: 5 finding(s), 0 ERROR, 0 WARN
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
docs/CODELAB.md                              the hands-on tutorial (30 minutes, no SDK needed)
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
media/qx-demo-v3.mp4                         the demonstration video itself (MP4, H.264, 1920x1080, 89.72 s)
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

**[docs/CODELAB.md](docs/CODELAB.md)** — a 30-minute tutorial that teaches a task on
QNX 8.0 (auditing the dispatch table of a resource manager) without needing
an SDK, a board or a licence: it works on a plain Python 3.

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

* **the eleven protocol rules and the migration advisory** — one line each in the table above, every one of them
  backed by an official BlackBerry QNX SDP 8.0 documentation page, with the
  quotation and the URL in **[RULES.md](RULES.md)**;
* **the benchmark on public QNX 8.0 code** — the linter is run on **17 real
  resource managers**, **seven of them published by QNX or BlackBerry
  themselves**, every file pinned to the exact commit that was read, with
  **one true positive and no false positive** on the current version (see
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

`media/qx-demo-v3.mp4` — 1 417 251 bytes, MP4 / H.264, 1920x1080, 25 fps,
89.72 s, no audio track (md5 `98ec689d13bed874bf2b144538a43d91`).
Its thumbnail is `media/qx-demo-thumbnail.png` (PNG, 1280x720), and the exact
title, description and steps for the mandatory YouTube upload are in
**[docs/YOUTUBE-VIDEO.md](docs/YOUTUBE-VIDEO.md)**.

Every sentence of the video is **burned into the picture** (English
subtitles, one per scene, no subtitle file): the video has no audio track at
all, so there is no music and no voice-over.

Every command shown in the video is a command of this repository, so the
jury can replay them as they are: the checker passes on BlackBerry's own
public resource manager, it catches the missing access gate in a
deliberately broken fixture and returns a non-zero exit code — the CI gate,
it reads a program split over several files as one program, it emits the
same findings as SARIF 2.1.0 alerts for GitHub code scanning, and the
benchmark on 17 real public QNX resource managers finds one real missing
access gate (`rpi_thermal/rpi_thermal.c:465`). The
shot that compiles the examples with `qcc` and runs them on a QNX 8.0 guest
under QEMU is **absent** from this video: the video was made before the QNX
SDP 8.0 licence existed, and that shot was **removed** rather than replaced
with a screen capture — **no compiler output was simulated**. The
compilation and the run were measured afterwards, with the licence (24 and
25 November 2026): their proof is **[docs/QNX8-PROOF.md](docs/QNX8-PROOF.md)**
and the fourth gallery picture, `media/qx-proof-4-qnx8-cible.png`. The shot list and the
honest reservations about it are in **[video/SCENARIO.md](video/SCENARIO.md)**.

## Licence

QX-PROBE code: Apache-2.0 (see `LICENSE`).
The example `examples/blackberry_eventfd_mgr.c` and the header
`examples/sys/eventfd.h` come from BlackBerry's public `shim-demo`
repository and are under Apache-2.0; the full licence header is kept at the
top of each file and the notice is in `NOTICE`.

AI assistance: this project was written with the assistance of a language
model. The official QNX 8.0 documentation and BlackBerry's public reference
code are the only factual sources cited.
