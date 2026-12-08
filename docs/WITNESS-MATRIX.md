# The witness fault matrix on QNX 8.0.0

`qx-witness` is the small program that runs on the QNX target and exercises a
resource manager through ten checks. Before trusting it on other code, we
asked a narrower question: when a manager breaks one of the ten behaviours,
does the witness notice, and does it blame the right check?

The archived capture
[`proofs/witness/x86_64-serial.log`](../proofs/witness/x86_64-serial.log)
answers it. It is the serial console of a QNX 8.0.0 x86-64 guest under QEMU
and holds eleven witness runs. Case 0 is our reference manager. Cases 1 to 10
are the same manager with one fault switched on, numbered as in
`enum qx_fault` in [`witness/protocol.h`](../witness/protocol.h). The manager
prints its fault number on the console as `QX_REF_READY n`. The same ten
switches are in today's
[`witness/receipt-fixtures/reference.c`](../witness/receipt-fixtures/reference.c).

The ten faults were seeded by us in our own reference manager: this calibrates the on-target witness.
It is not the analyzer's recall, which is unknown.

## Matrix

Each check carries, in the capture itself, a short sentence quoted from the
QNX 8.0 documentation and the address of its page. Values and errno are the
ones printed by the witness.

| Check | Sentence quoted in the capture | QNX 8.0 page | Reference manager (case 0) | With the seeded fault |
| --- | --- | --- | --- | --- |
| `read-access` | "The client didn't open the resource for read access." | [iofunc_read_verify](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html) | PASS (value -1, errno 9) | FAIL in case 1 (value 1, errno 0) |
| `write-access` | "The client didn't open the resource for write access." | [iofunc_write_verify](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_write_verify.html) | PASS (value -1, errno 9) | FAIL in case 2 (value 0, errno 0) |
| `reply-bound` | "required by POSIX to never be greater than nbytes" | [read](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/read.html) | PASS (value 1, errno 0) | FAIL in case 3 (value 2, errno 0) |
| `unknown-xtype` | "you should reply with ENOSYS." | [read_write_Unexpected_extended_types](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/read_write_Unexpected_extended_types.html) | PASS (value -1, errno 89) | FAIL in case 4 (value 1, errno 0) |
| `positioned-eof` | "If the starting position is at or after the end of file, read() returns zero." | [read](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/read.html) | PASS (value 0, errno 0) | FAIL in case 5 (value 1, errno 0) |
| `unknown-devctl` | "otherwise the call to devctl() will return ENOTTY." | [iofunc_devctl_default](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_devctl_default.html) | PASS (value 25, errno 25) | FAIL in case 6 (value 0, errno 0) |
| `position-preserved` | "Read from a file without moving the file pointer" | [pread](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/p/pread.html) | PASS (value 0, errno 0) | FAIL in case 7 (value 1, errno 0) |
| `combine-order` | "the library will call our io_lseek and io_read handlers for us in turn." | [combine_CombineMsgHandling](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/combine_CombineMsgHandling.html) | PASS (value 0, errno 0) | FAIL in case 8 (value 1, errno 0) |
| `zero-read` | "as would be the case of a read of zero bytes" | [read_write_Sample_IO_READ](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/read_write_Sample_IO_READ.html) | PASS (value 0, errno 0) | FAIL in case 9 (value 1, errno 0) |
| `ocb-release` | "releases the memory associated with it." | [iofunc_close_ocb_default](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_close_ocb_default.html) | PASS (value 32, errno 0) | FAIL in case 10 (value 5, errno 23) |

Case 0 passes the ten checks. Each seeded case fails one check and passes the
other nine, and the ten failing checks are all different.

## Replay

No SDK, no QEMU and no network are needed. From the repository root:

```sh
python3 -I -B scripts/check-witness-matrix.py
```

The script reads the capture as bytes, looks for the `8.0.0` banner and the
`QX_MATRIX_COMPLETE` marker, recounts the verdicts of the eleven cases, prints
the table and `10/10`, and exits 0. When a condition is missing it prints
`matrix incomplete` instead of `10/10` and exits 1.
To check another capture, pass `--log <path>`.

## Limits

- The capture holds one boot of the guest, followed by the eleven cases. The
  guest script that ran the eleven cases is not in this repository. What is
  replayed here is the recount of the archived capture, not the runs.
- One guest, one architecture (x86-64 under QEMU), one reference manager.
- A fault outside these ten behaviours is outside what this matrix shows.
- The matrix says nothing about `qx_probe.py`, the static analyzer. Its
  measured results are in [BENCHMARK.md](BENCHMARK.md).
