# What the AI drafts got wrong on QNX 8.0

The [AI benchmark](AI-BENCH.md) counted how many drafts failed. This page
reads the archived compiler and serial logs to say why. Nothing was measured
again for it.

One model, 20 drafts: a small sample.
Of 24 frozen prompts, 20 returned a draft. 11 of the 20 first drafts failed on
QNX 8.0: 9 did not compile and 2 compiled and failed on the target. After
repair, 1 of 20 still failed. The figures come from
[`bench/ai/RESULTS.json`](../bench/ai/RESULTS.json).

## Replay

No SDK, no QEMU and no network are needed. From the repository root:

```sh
python3 -I -B bench/ai/traps.py
```

The script recounts the figures on this page from the published drafts and
logs, and exits 1 if an archived count differs.

## Four failure patterns in the logs

| What the draft did | Drafts | Evidence in this repository | QNX 8.0 documentation |
| --- | --- | --- | --- |
| Reached the OCB through a `RESMGR_OCB_T *` parameter, for example `ocb->offset` | 9 of the 9 compile failures | [`pool-1.c` line 18](../bench/ai/drafts/codex/pool-1.c#L18) declares the parameter and [line 32](../bench/ai/drafts/codex/pool-1.c#L32) uses it. [`qcc.log` line 5](../bench/ai/evidence/codex/pool-1/first/qcc.log#L5): "request for member 'offset' in something not a structure or union" | [resmgr_io_funcs_t](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/resmgr_io_funcs_t.html): "In order to correctly define RESMGR_OCB_T, #include &lt;sys/iofunc.h&gt; before &lt;sys/resmgr.h&gt;" |
| Compared `ioflag` with `O_RDONLY` in its open handler | 1 of the 2 target failures (`interrupt-1`) | [`interrupt-1.c` line 46](../bench/ai/drafts/codex/interrupt-1.c#L46) compares the access mode with `O_RDONLY`, and the handler returns `EROFS` when they differ. [`serial.log` line 9](../bench/ai/evidence/codex/interrupt-1/first/serial.log#L9): "open: Read-only file system" | [_io_connect](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/_io_connect.html): "O_RDONLY (0) is converted to _IO_FLAG_RD (0x01)" |
| Read `msg->i.ioflag` from an `io_open_t` | 2 (`devctl-3`, `pool-2`), already counted in the 9 | [`devctl-3.c` line 20](../bench/ai/drafts/codex/devctl-3.c#L20) with [`qcc.log` line 2](../bench/ai/evidence/codex/devctl-3/first/qcc.log#L2), and [`pool-2.c` line 18](../bench/ai/drafts/codex/pool-2.c#L18) with [`qcc.log` line 2](../bench/ai/evidence/codex/pool-2/first/qcc.log#L2): "'io_open_t' has no member named 'i'" | None cited |
| Its two requested paths never appeared on the target | 1 of the 2 target failures (`paths-1`) | [`serial.log` lines 9 and 11](../bench/ai/evidence/codex/paths-1/first/serial.log#L9): `QX_NO_PATH` for both paths. The published [repair](../bench/ai/revisions/codex/paths-1/round-1.c) removes the draft's own open handler ([`paths-1.c` line 21](../bench/ai/drafts/codex/paths-1.c#L21)) and passed. Cause not established | None cited |

## What the logs support

**OCB access.** In the 9 failing builds the compiler also warns
"dereferencing 'void *' pointer" on the same lines: at that point
`RESMGR_OCB_T` was not the iofunc OCB structure. The 20 drafts all include
`<sys/dispatch.h>` before `<sys/iofunc.h>`. The 9 drafts that name
`RESMGR_OCB_T` are exactly the 9 compile failures, and the 11 drafts that name
`iofunc_ocb_t` compiled with the same include order. The repair of `pool-1`
changes one word,
[`RESMGR_OCB_T` to `iofunc_ocb_t`](../bench/ai/revisions/codex/pool-1/round-1.c#L18),
and that revision passed.
Each draft does list `<sys/iofunc.h>` before its own `<sys/resmgr.h>` line.
For the QNX note to apply, `<sys/dispatch.h>`, listed first, would have to
bring in `<sys/resmgr.h>` already; we have not checked that in the SDK headers.
The include-order explanation is consistent with the QNX note; it is confirmed by two ten-line builds (proofs/ai-traps/).

**Access mode.** The benchmark reader opens the path with `O_RDONLY`
([`read-check.c` line 30](../bench/ai/read-check.c#L30)) and got "Read-only
file system", the text of `EROFS`, which the `interrupt-1` open handler
returns when its comparison with `O_RDONLY` fails. The documented conversion
of `O_RDONLY` to `_IO_FLAG_RD` is consistent with that refusal. The
[repair](../bench/ai/revisions/codex/interrupt-1/round-1.c#L46) tests
`_IO_FLAG_WR` instead, among other edits, and passed.

## What this does not show

- The cohort is one model on one prompt set. These are observations about
  20 drafts, not about AI-written code in general.
- In the archived run none of the analyzer's 115 findings explained a failure, and the current revision reports nothing on these drafts.
  The 115 findings came from the revision frozen for the benchmark (commit
  `f469d49`); the breakdown is in [AI-BENCH.md](AI-BENCH.md).
- The repairs used compiler and serial diagnostics and source inspection as
  well as the tool's output. They are not evidence that the analyzer
  explains these failures.
- For `paths-1` the logs show the symptom and nothing more. Its repair
  removes the draft's own open handler and passed; the cause is still not
  established.

What's next: turn the two documented traps into rules, and judge them on a new cohort.
