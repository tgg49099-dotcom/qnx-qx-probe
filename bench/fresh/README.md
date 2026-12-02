# Public-file validation · 2026-12-02

The population contains 151 distinct Git blobs. The pool covers locally
available public QNX-related repositories inventoried for b1, plus the
DesignMaster-Solutions and Himmele repositories. The initial text filter
takes C/C++ files containing resource-manager, dispatch or iofunc headers
or entry points. It filters by text, including comments and declarations.
Files listed in b1 by repository and path, and blobs matching any b1
SHA-256, were excluded. The a9 drafts were never in this population.
[Population and Git revisions](pool.tsv)

1. Sort candidate records lexicographically by repository, commit, path
   and hash. Draw 40 without replacement with
   `random.Random(20261202).sample(pool, 40)`.
2. From the remaining files matching both
   `\bresmgr_attach\s*\(` and `\biofunc_func_init\s*\(`, draw up to 10
   with seed 20261203. Four were eligible, so this is a small census in
   random order. The first draw includes one additional manager.
3. Before running the command, inspect each file for the applicable
   source-level contracts. Record the pinned revision, SHA-256, verdict
   and review note. Scan one file per invocation in JSON mode.
4. After the first draw revealed a false QX007 advice in a dispatch
   library, narrow QX007 to files with a registration. Separately, a9
   prompted an exception for handlers that unconditionally reject the
   request. Freeze the resulting engine. Remove the 44 already seen files
   and draw 40 from the remaining 107 with seed 20261204. Freeze the new
   labels before scanning.

The first-pass labels SHA-256 is
`20dc37aac9ff1ba55970b9a7a575136b5e1b191414b70ded7d62c40948894c56`.
The engine and final label digests are recorded in [FROZEN.sha256](FROZEN.sha256).
[First labels](labels.tsv) · [First scan](observations.json) ·
[First files rescanned after tuning](first-recheck.json) ·
[Final labels](second-labels.tsv) · [Final scan](final-observations.json)

| Draw | Files | True findings | False ERROR | False WARN | False INFO | Labelled defects missed |
|---|---:|---:|---:|---:|---:|---:|
| First random mixed draw | 40 | 0 | 0 | 0 | 1 | 0 of 0 |
| First manager supplement | 4 | 0 | 0 | 0 | 0 | 0 of 0 |
| Final unseen draw on frozen engine | 40 | 0 | 0 | 0 | 3 | 0 of 0 |

For the final draw, the false-ERROR rate per file was 0/40 (0%, two-sided
95% Wilson interval 0–8.8%). All three false findings were QX003 advice
after mistaking a library message structure for a handler table
(`ctrl.msg = msg` in chroot, chdir and rename). Counting all severities,
3/40 files received false findings (7.5%, Wilson 95% 2.6–19.9%). No ERROR
was emitted, so the false share among ERROR findings is undefined. No
labelled defect was observed, so recall is undefined.

The labels cover source patterns reviewed within the rule scope. They came
from one reviewer, with independent checks of the SDK table declarations,
file hashes and counts. No public sample code was run. The final draw contains 38 OpenQNX files out of 40. The pool is heavily
concentrated in OpenQNX library and support files and is unsuitable for
estimating error rates on QNX 8 drivers in general. The five manager files
in the first draw and supplement had no false ERROR (0/5, Wilson 95%
0–43.4%). Their native behaviour was outside this review.
