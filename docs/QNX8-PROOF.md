# The QNX 8.0 proof of QX-PROBE

The evidence below covers the host checks, the SDK build and the dated QNX target run.

## What is proved here, and what is not

* **PROVED, and replayable today:** the linter runs on QNX 8.0 code -- on the
  control example written after the QNX 8.0 documentation, and on 17 real QNX resource
  managers written by other people, seven of them published by QNX or
  BlackBerry themselves.  The corpus is pinned to a commit: the result does not
  depend on what those repositories look like today.
* **PROVED, and replayable today:** every rule of the linter is backed by a
  page of the official BlackBerry QNX SDP 8.0 C Library Reference.  14 pages,
  36 quotations, re-read on **12 and 14 November 2026** and re-verified on **17 November 2026**: the URL, the HTTP code and
  the SHA-256 of each page are in the table below.
* **MEASURED, and replayable today:** the compilation of the C examples for
  QNX 8.0.  The SDP 8.0 (free non-commercial *QNX Everywhere* licence) was
  installed on **24 November 2026**: `scripts/qnx8-proof.sh` compiles the
  three examples with the real `qcc -Vgcc_ntox86_64`, reads the ELF header
  of each binary (**3/3 are QNX 8.0 x86_64 executables**), runs the linter
  on them, and writes the real output under `proofs/`.  On a machine without
  the SDK, the same command says exactly what is missing and exits 2: **it
  simulates nothing.**
* **MEASURED on 25 November 2026:** the **run** of those binaries on a live
  QNX 8.0 target.  On **25 November 2026** the three binaries built by the
  real `qcc` were copied to a **QNX 8.0 x86_64 target** (the QEMU image of the
  SDP 8.0, built by `mkqnximage`), started there, and each resource manager
  **attached its path** in the QNX pathname space (`/dev/qxprobe-demo`,
  `/var/run/qxprobe-status`, `/dev/qxprobe-official`).

The control example was rewritten in December 2026; the build and target runs of 24–25 November were made on the earlier version. On 9 December 2026 the rewritten example was built again with `qcc -Vgcc_ntox86_64 -Werror` (exit code 0, ELF header read: a QNX 8.0 x86_64 executable; `proofs/build-2026-12/control-example-x86_64-build.txt`, `proofs/build-2026-12/qnx8-proof-x86_64-console.txt`), and it was run on a QNX 8.0 x86_64 image under QEMU without network: `/dev/qxprobe-official` appeared and a one-byte read returned `1` (`proofs/build-2026-12/control-example-x86_64-serial.log`). The same day the three examples were compiled for aarch64le with `qcc -Vgcc_ntoaarch64le` (`proofs/build-2026-12/qnx8-proof-aarch64-console.txt`); they were not run on an aarch64 target.

Reproduce the host checks with `bash scripts/run_tests.sh`. With SDP 8.0
installed, reproduce the build and ELF checks with `bash scripts/qnx8-proof.sh`.

## The fourteen official pages

Each page is fetched again by the control: it must answer HTTP 200, and its
SHA-256 is compared with the one measured on 17 November 2026.  A page that
QNX has changed since is reported as **DRIFT**, not as a failure: the proof
says what was read, and on which date.

| ID | the page | the URL | the sha256 read on 17 November 2026 | cited in |
|---|---|---|---|---|
| P01 | resmgr_attach | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_attach.html | 407c212bd880a3fef90416adbeda284700b0b41635ba7dbfbdef6eedbf6c2988 | RULES.md:22 |
| P02 | resmgr_io_funcs_t | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_io_funcs_t.html | 834320546295228f04eb7ae8061226f4a26cb090ace1aed1286aa924c16c7089 | RULES.md:22 |
| P03 | iofunc_func_init | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_func_init.html | 58b304930c31820b7ab4d75ad9cc85b8ac98e0bf9dc9d6303fcabdd422e1aa16 | RULES.md:22 |
| P04 | resmgr_connect_funcs_t | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_connect_funcs_t.html | dbfd55d1ac1c512f38d5e0cadaf8e1e4851876b0e65ed8209d7333a2ee3acfe7 | RULES.md:84 |
| P05 | iofunc_read_verify | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html | 2b71f10d237da190f8539414fe0e821cac3c9ac39740686ad54a113b9fc3f2d6 | RULES.md:141 |
| P06 | iofunc_write_verify | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_write_verify.html | 720cc573dfa01f73d48f1ec121621cf3dbe88b98a754a160dd5bd1435d495b41 | RULES.md:141 |
| P07 | iofunc_read_default | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_default.html | 5284ec123d3608543354f507be599950f5233b3032241cd06d1262f9861feb4e | RULES.md:141 |
| P08 | iofunc_write_default | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_write_default.html | 53b303a54703dff4301954db3ee1c646f400cc1822d8f32135e49204f19ea91d | RULES.md:141 |
| P09 | resmgr_block | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_block.html | 0fc092ec002f37c404dc30f648bfeff97becb823c79c2a12d7f5be1b731920d8 | RULES.md:208 |
| P10 | dispatch_block | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/d/dispatch_block.html | be8018824dd9c360a65e2c235f460910c00f6d9143d3095adf31e1eaea017bbd | RULES.md:208 |
| P11 | resmgr_handler | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_handler.html | b389a8bb42d0a19ef4f29769c8bd5d8c1b7aeebb9cf5c4e3e67a82dfc5647700 | RULES.md:249 |
| P12 | dispatch_handler | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/d/dispatch_handler.html | dac937a6c321f21f286addb3066aea4750be014592d3beaf8173b9e888c5dd3b | RULES.md:249 |
| P13 | resmgr_context_t | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_context_t.html | 75b5116faccbdb0ce4bef942d7bdbe155cead55074489044f7255a37c5ed0b6f | RULES.md:292 |
| P14 | _resmgr_nparts | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/_resmgr_nparts.html | ffbe0dc88e41c62097646e0fa8563aa959ae8d27804b4123867c9a3ecce16697 | RULES.md:292 |

## The rules and their official API

Every rule of the linter names an official function of the QNX 8.0 C Library
Reference, and the line of `RULES.md` that carries the citation says so.

| ID | the rule | the official API | the URL of that API | in RULES.md |
|---|---|---|---|---|
| R01 | QX001 — no dispatch table wired | resmgr_attach | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_attach.html | RULES.md:22 |
| R02 | QX002 — `iofunc_func_init()` is asked to fill more entries than the table holds | iofunc_func_init | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_func_init.html | RULES.md:84 |
| R03 | QX003 — a slot points at a function not found in the analysed files | resmgr_io_funcs_t | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_io_funcs_t.html | RULES.md:120 |
| R04 | QX004 — the `iofunc_*_verify()` access gate is missing | iofunc_read_verify | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html | RULES.md:141 |
| R05 | QX005 — the path mounted by `resmgr_attach()` is relative | resmgr_attach | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_attach.html | RULES.md:188 |
| R06 | QX006 — no message loop | resmgr_block | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_block.html | RULES.md:208 |
| R07 | QX007 — the loop blocks but no handler is called | resmgr_handler | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_handler.html | RULES.md:249 |
| R09 | QX009 — the reply returns more parts than the IOV holds | resmgr_attach | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_attach.html | RULES.md:292 |
| R10 | QX010 — the number of slots of `iofunc_func_init()` is a macro | iofunc_func_init | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_func_init.html | RULES.md:312 |
| R11 | QX011 — an automatic dispatch table is never initialised | iofunc_func_init | https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_func_init.html | RULES.md:320 |

## The captures

The terminal commands shown are from the dated captures.

| ID | the image | the command that produced it | the sha256 of the image | what it shows |
|---|---|---|---|---|
| C01 | media/qx-proof-1-real-corpus.png | python3 -I scripts/benchmark-corpus.py | 697e70ad1033c3dca9b96b059c1be38fa3cc5b36448821d8e5b80c89de8fb888 | the linter on 17 real QNX resource managers, one real defect found |
| C04 | media/qx-proof-4-qnx8-target.png | Archived target run, 25 November 2026 | b6eaf765b4febbb6c6696d7b16655eba26bad7ff13b9ac726d589c023585754e | the three binaries built by the real qcc ran on a live QNX 8.0 target: each resource manager attached its path |

## The codelab

The [codelab](CODELAB.md) leads readers through a working QNX 8.0
resource manager and seven one-line changes. The [serial recordings](../proofs/codelab/README.md)
back the Python-only route. The SDK route rebuilds the guest and compares
new observations with the archived evidence.
