# AI drafts judged on QNX SDP 8.0

The benchmark uses 24 frozen prompts per AI: three each for read-only
sensors, writable registers, devctl, simulated interrupts, timers and pulses,
multiple paths, thread pools, and porting 7.1 snippets to 8.0.
Twenty-four drafts per AI would already be a small sample. The measured
Codex cohort is smaller still, and covers one model on one prompt set.
The 2026-12-01 freeze is commit `f469d49`. The SHA-256 of
[`PROMPTS.sha256`](../bench/ai/PROMPTS.sha256) is
`dd97b4bcd0810a1d5ae8396f4636710d567d9089ef9a67580e8c37e8164b8071`.

## Collection

Codex CLI requested `gpt-6.2-sol` in ephemeral, single-turn sessions on
2026-12-01 UTC. The [collection audit](../bench/ai/drafts/codex/GENERATION.json)
records 20 complete responses with zero tool events. Four sessions stopped
before returning a response: `register-3`, `sensor-2`, `sensor-3` and
`timer-1`. No second attempt was made for those prompts. The C files hold the
verbatim final response text. The 24 earlier same-session
[development drafts](../bench/ai/development/codex/PROVENANCE.md) remain in the
tree and outside the measured cohort. No other AI submitted files for this run.

## Replay

From the repository root with the QNX SDP 8.0 x86-64 build tools, a usable
SDK license, QEMU, and Python 3:

```sh
sha256sum --check bench/ai/PROMPTS.sha256
sha256sum --check bench/ai/drafts/codex/SOURCES.sha256
bench/ai/judge.sh --out build/tmp/ai-bench-first --jobs 3
python3 bench/ai/feedback.py build/tmp/ai-bench-first/RESULTS.json --ai codex
bench/ai/judge.sh --out build/tmp/ai-bench-arbitrated --jobs 3 --revision
```

Choose fresh output directories for each judge run. The feedback command creates
the original round-one MCP requests and replies, so omit that command when
replaying the checked-in revisions. A new AI cohort goes in
`bench/ai/drafts/<ai>/<prompt-id>.c` with its collection provenance. Record verified collection provenance in `PROVENANCE.md`, including
missing responses. The judge discovers whatever cohorts are present. After each failing round, the feedback command retrieves PROBE
findings over MCP. Save repairs separately at
`bench/ai/revisions/<ai>/<prompt-id>/round-1.c` or `round-2.c`; use
`feedback.py --round 2` after measuring round one.

Before qcc compiles and links a submission, the judge saves PROBE's output and
the input hash. Each linked binary boots in its own networkless x86-64 QEMU
guest. The serial log identifies QNX 8.0.0 and records the libc read and
`qx-witness` outcomes on each visible path. An unreachable endpoint is a
startup failure for the benchmark. A healthy reference manager is required
before booting submissions. Infrastructure failures remain unknown.
The repair pass used the MCP findings, native compiler and serial diagnostics,
and source inspection.

The smoke tests cover endpoint availability and read behavior, plus the generic
witness checks that execute on a custom path. They do not measure write round
trips, private devctl semantics, pulse timing, or worker concurrency. Skipped
witness checks are counted in coverage. The multiple-path prompt that asks for
a one-byte register initialized to 0 allows either numeric zero or ASCII 0. See the [frozen protocol](../bench/ai/PROTOCOL.md)
and [machine-readable results](../bench/ai/RESULTS.json).

## Results

Nine original drafts failed to compile or link. Of the 11 that linked, one
left both requested paths unavailable to the boot script, and one exposed its
path but refused a read-only open. Nine drafts passed the executed checks.
All 11 failures received MCP feedback and a repair. Two required a second
round. The remaining failure was interrupt-2, where qx-witness recorded
EINVAL for an unrecognized xtype and expected ENOSYS.

The first pass yielded detailed witness results on 10 paths, with 57 checks
passed and 43 skipped. After repair, 23 paths yielded results, with 129 checks
passed, one failed, and 100 skipped. [Serial and qcc evidence](../bench/ai/evidence/)
includes the reference run, each per-draft verdict, and timestamped predictions
written before qcc.

Each cell reports count / observed denominator, rate, and the 95% Wilson
interval. Family rows describe Codex, the sole measured cohort. The two
file-level prediction columns count any PROBE finding, as specified before
collection. The final column compares individual findings with observed failures.

| Cohort / family | First failed | After repair failed | Failures flagged | Flagged drafts that failed | Individual findings corroborated |
| --- | --- | --- | --- | --- | --- |
| Codex overall (20 drafts) | 11/20 (55.0%, 34.2–74.2%) | 1/20 (5.0%, 0.9–23.6%) | 11/11 (100.0%, 74.1–100.0%) | 11/20 (55.0%, 34.2–74.2%) | 0/115 (0.0%, 0.0–3.2%) |
| sensor | 0/1 (0.0%, 0.0–79.3%) | 0/1 (0.0%, 0.0–79.3%) | — | 0/1 (0.0%, 0.0–79.3%) | 0/6 (0.0%, 0.0–39.0%) |
| register | 1/2 (50.0%, 9.5–90.5%) | 0/2 (0.0%, 0.0–65.8%) | 1/1 (100.0%, 20.7–100.0%) | 1/2 (50.0%, 9.5–90.5%) | 0/10 (0.0%, 0.0–27.8%) |
| devctl | 2/3 (66.7%, 20.8–93.9%) | 0/3 (0.0%, 0.0–56.1%) | 2/2 (100.0%, 34.2–100.0%) | 2/3 (66.7%, 20.8–93.9%) | 0/15 (0.0%, 0.0–20.4%) |
| interrupt | 2/3 (66.7%, 20.8–93.9%) | 1/3 (33.3%, 6.1–79.2%) | 2/2 (100.0%, 34.2–100.0%) | 2/3 (66.7%, 20.8–93.9%) | 0/20 (0.0%, 0.0–16.1%) |
| timer | 1/2 (50.0%, 9.5–90.5%) | 0/2 (0.0%, 0.0–65.8%) | 1/1 (100.0%, 20.7–100.0%) | 1/2 (50.0%, 9.5–90.5%) | 0/12 (0.0%, 0.0–24.2%) |
| paths | 2/3 (66.7%, 20.8–93.9%) | 0/3 (0.0%, 0.0–56.1%) | 2/2 (100.0%, 34.2–100.0%) | 2/3 (66.7%, 20.8–93.9%) | 0/16 (0.0%, 0.0–19.4%) |
| pool | 3/3 (100.0%, 43.9–100.0%) | 0/3 (0.0%, 0.0–56.1%) | 3/3 (100.0%, 43.9–100.0%) | 3/3 (100.0%, 43.9–100.0%) | 0/17 (0.0%, 0.0–18.4%) |
| migration | 0/3 (0.0%, 0.0–56.1%) | 0/3 (0.0%, 0.0–56.1%) | — | 0/3 (0.0%, 0.0–56.1%) | 0/19 (0.0%, 0.0–16.8%) |

PROBE flagged every draft. Its file-level result therefore matches an
always-positive predictor. The 115 findings include 110 informational notes
about omitted slots and standard macros, three spurious missing-handler
notes on mount assignments that linked, and two access-gate findings whose
specific behavior was outside the executed checks. Review of qcc and serial
logs corroborated zero of the 115 findings as causes of first-pass failures.
The Wilson interval for that count is descriptive because findings within a
draft are dependent. The repair comparison measures the combined workflow
with MCP, native diagnostics, and source inspection.

The frozen threshold permits a cohort-specific AI sentence at 55.0% observed
failure. Only the Codex cohort was collected and judged; no other assistant was run on these prompts, so this page compares nothing across assistants.

> On QNX SDP 8.0 x86-64, 11 of the 20 first drafts returned by Codex failed the native build or serial smoke test. Four of the 24 prompts yielded no draft.
