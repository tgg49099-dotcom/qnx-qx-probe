# QNX 8 receipts

| Rule | Witness check |
| --- | --- |
| QX001 | None |
| QX002 | None |
| QX003 | None |
| QX004 | `read-access` for `read` and `write-access` for `write` |
| QX005 | None |
| QX006 | None |
| QX007 | None |
| QX008 | None (rule retired) |
| QX009 | None |
| QX010 | None |
| QX011 | None |
| QX020 | None |

The two QX004 checks test the actual refusal on the target. The receipt keeps
the expected verdict **FAIL** (field `prediction`) and the observed result
**PASS** or **FAIL**. Another access-control mechanism can explain a **PASS**.
Informational QX004 findings ask for a manual review and carry the status
"not verifiable on target".

`reply-bound` checks the number of bytes, whereas QX009 counts the parts of the
IOV. The eight checks outside QX004 stay in the log and in the run summary.

## Usage

From the repository, with the Python standard library alone for the host command.

```sh
python3 qx_probe.py prove witness/receipt-fixtures/reference.c
python3 qx_probe.py prove witness/receipt-fixtures/reference.c --replay
python3 witness/receipt-fixtures/make-variants.py /tmp/qx-variants
python3 qx_probe.py prove /tmp/qx-variants/variant-01.c --replay
```

PROBE prints the findings and the ten witness verdicts. It writes the SARIF to
`qx-probe.sarif` by default. `--sarif` changes that output, `--receipts` changes
the root of the archives, and `--device` gives the path of the guest device
(default `/dev/qx-ref`). On a different device, the witness keeps its
restrictions for the checks reserved for the reference case. PROBE expects a
self-contained manager that compiles from a single C file.

Target mode uses `QNX_HOST` and `QNX_TARGET` if they are set, or the SDK in
`/opt/qnx800`. It compiles with `qcc`, builds a throwaway image with `mkifs`
and boots x86_64 QEMU with `-cpu max` and no network. The account that runs
`qcc` needs write access to its licence directory. If the SDK is missing,
PROBE switches to replay automatically. A build or boot error stops the
command.

Each archive ties together the file name, the SHA-256 of its bytes and the
device. The file `current` holds the hash of the latest raw log. Replay checks
that hash, the source hash emitted by the witness and the content of each
receipt, recomputed from the log and the analysis. It keeps the UTC time of
the witness and prints `REPLAY`. A tampered receipt or log, or a missing
archive, gives exit code 2; when no receipt is archived for the file, the
message says so and shows a command that works. Exit code 0 confirms that the
evidence was produced or checked, including when the witness verdict is FAIL.

A covered finding carries its receipt in `result.properties.targetReceipt`.
`run.properties.targetExecution` groups the ten observations and their
origin, including for variants with no static finding.
