# Your first QNX 8.0 resource manager — and seven ways to break it

## Overview

Build a small resource manager that exposes a fixed string as a file, then
change one line at a time. You'll compare what the QX-PROBE source checker
sees on your host with what a QNX 8.0 witness observes when it opens, reads,
seeks and closes the file.

- **Without the SDK**, use Bash, Git and Python 3.10+ on your host. You write
  and check the same C file, then read the archived QNX serial output.
- **With the SDK**, use a Linux host with those tools, an installed and
  licensed QNX SDP 8.0 with the x86-64 QEMU target components, and
  `qemu-system-x86_64` on your PATH. The same step commands build a fresh
  boot image and run the manager and witness over the emulator's serial
  console. The guest has networking disabled.

On a prepared Linux host, the author’s SDK walkthrough took **4 min 32 s**. Repeating the commands with archived output took **55 s** after reading the lab. See the [dry-run record](CODELAB-DRYRUN.md)
for how these were timed.

The exercise assumes you can read basic C. SDK installation and licence setup
happen before the lab. For each change, predict the client-visible result
before you run the command. Keep a note of your prediction, the host exit
code and the witness exit code. Compare the three after the final repair.

## Set up your workspace

Open a dedicated Bash terminal in a new, empty, writable directory.
The first command puts temporary files in this directory. The clone goes
in its `qnx-qx-probe` subdirectory. If you have been given a local snapshot
of the repository, set the shell variable `QX_CODELAB_REPO` to its absolute
path before starting. Git clones the snapshot's committed default branch.

```console
$ export TMPDIR="$PWD"
$ git clone --quiet "${QX_CODELAB_REPO:-https://github.com/tgg49099-dotcom/qnx-qx-probe.git}" qnx-qx-probe
$ cd qnx-qx-probe
$ unset QX_CODELAB_MODE
```

**SDK route only.** If the SDP is installed somewhere other than
`/opt/qnx800`, set `QNX_SDP_ENV` to the absolute path of its
`qnxsdp-env.sh` first. Use a host user with a writable QNX licence
directory. Run these setup commands in the same terminal as the lab.

```console
$ source "${QNX_SDP_ENV:-/opt/qnx800/qnxsdp-env.sh}" >/dev/null
$ export QX_CODELAB_MODE=sdk
```

Keep your terminal at the clone root for the rest of the lab. The
without-SDK route uses [the recorded serial files](../proofs/codelab/README.md).
The SDK route also saves its new raw logs as `build/codelab/<step>-serial.log`
and compares the displayed lines with the recordings. A boot or comparison
error stops the command. The displayed `QX_EXIT` belongs to the guest
witness. A successful lab command can therefore show `QX_EXIT 1`.

## Step 0 — Wire and run the resource manager

Open [the C starter](../examples/codelab/manager.c.in) in your editor. In
`main()`, follow the setup in order. `dispatch_create_channel()` supplies
the dispatch handle. `iofunc_func_init()` fills the connection and I/O
tables with defaults. `resmgr_attach()` registers `/dev/qx-ref` and
binds requests for it to the handler tables. The dispatch loop blocks
for a message and hands it to the handler.

Write the missing read assignment in the command below. It wires both
read slots to the supplied `ref_read()` implementation and creates
`build/codelab/manager.c`. Open the generated file and find the
assignment immediately after `iofunc_func_init()`.

```console
$ python3 scripts/codelab.py write 'io.read = io.read64 = ref_read;'
Wrote build/codelab/manager.c
```

Trace one ordinary read before running the baseline. The read handler
checks access, picks a supported extended type, takes the smaller of
the requested count and the bytes available, then fills one I/O vector.
The open control block (OCB) holds the current offset for that open
instance. A zero-byte reply can return zero I/O vectors. Find those two
return paths, and identify which one updates the OCB offset.

On the SDK route, the next command cross-compiles with `qcc`, builds an
initial filesystem image (IFS) with `mkifs` and boots it in QEMU. The guest runs `cat /dev/qx-ref`
and then starts the witness. The first target line below is the string
that `cat` reads from the resource. The remaining target lines are the
witness readings and its exit code. The without-SDK route replays the
corresponding lines from [step 0's serial capture](../proofs/codelab/0-serial.log).

```console
$ python3 scripts/codelab.py step 0
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
QNX witness
PASS read-access (value=-1 errno=9) expected EBADF after O_WRONLY open
PASS write-access (value=-1 errno=9) expected EBADF for a header-only write
PASS reply-bound (value=1 errno=0) expected byte count at most one
PASS unknown-xtype (value=-1 errno=89) expected ENOSYS for unrecognized xtype
PASS positioned-eof (value=0 errno=0) expected empty reply at reported EOF
PASS unknown-devctl (value=25 errno=25) expected ENOTTY for the fixture's unused command
PASS position-preserved (value=0 errno=0) expected unchanged current position after pread
PASS combine-order (value=0 errno=0) expected seek to EOF before the read
PASS zero-read (value=0 errno=0) expected zero status and no reply bytes
PASS ocb-release (value=32 errno=0) completed sequential open/close cycles
QX_EXIT 0
```

The two host findings are advice about handler names in a chained
assignment. The native build resolves the actual references. Only ERROR
fails the host scan. The edited files below all have the same source scan
result. The witness measures behaviour that these checks do not cover.

For steps 1–7, find the old line in `build/codelab/manager.c` before
running the command. The command makes the edit for you. Reopen or reload
the file afterward to inspect the new line. Apply the separate repair
command before moving to the next step.

## Step 1 — Accept an extended type you never implemented

Find the mask of `msg->i.xtype` and the guard that accepts ordinary and positioned reads. Turn that guard off. Predict whether the witness sees a byte count or an error for its unrecognized type.

```diff
-    if (xtype != _IO_XTYPE_NONE && xtype != _IO_XTYPE_OFFSET)
+    if (0)
```

[Serial capture for step 1](../proofs/codelab/1-serial.log).

```console
$ python3 scripts/codelab.py step 1
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL unknown-xtype (value=1 errno=0) expected ENOSYS for unrecognized xtype
QX_EXIT 1
```

For an unhandled extended type, QNX says “you should reply with ENOSYS.” [QNX SDP 8.0 · Writing a Resource Manager · Unexpected extended types](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/read_write_Unexpected_extended_types.html)

The guest returned one byte as if this were an ordinary read. Restore the type check so the unrecognized type gets `ENOSYS`.

```console
$ python3 scripts/codelab.py repair 1
Restored step 1
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Step 2 — Wrap a positioned read at EOF

Find the offset in the positioned request. Redirect an offset exactly at EOF to zero. Predict what happens to a request for one byte at the reported file size.

```diff
-        offset = positioned->position.offset;
+        offset = positioned->position.offset == ocb->attr->nbytes ? 0 : positioned->position.offset;
```

[Serial capture for step 2](../proofs/codelab/2-serial.log).

```console
$ python3 scripts/codelab.py step 2
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL positioned-eof (value=1 errno=0) expected empty reply at reported EOF
QX_EXIT 1
```

“If the starting position is at or after the end of file, `read()` returns zero.” [QNX SDP 8.0 · C Library Reference · read()](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/r/read.html)

The guest returned one byte. Restore the direct assignment so the available-byte calculation returns zero at EOF.

```console
$ python3 scripts/codelab.py repair 2
Restored step 2
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Step 3 — Report success for an unimplemented device command

Find `ref_devctl()`. Give the fixture’s reserved, unimplemented command a successful empty reply. Predict the result of `devctl()`.

```diff
-    return iofunc_devctl_default(ctp, msg, ocb);
+    return msg->i.dcmd == QX_UNKNOWN_DCMD ? _RESMGR_NPARTS(0) : iofunc_devctl_default(ctp, msg, ocb);
```

[Serial capture for step 3](../proofs/codelab/3-serial.log).

```console
$ python3 scripts/codelab.py step 3
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL unknown-devctl (value=0 errno=0) expected ENOTTY for the fixture's unused command
QX_EXIT 1
```

“The command isn’t one that this function handles.” QNX adds that if the manager leaves it unhandled, “the call to `devctl()` will return ENOTTY.” [QNX SDP 8.0 · C Library Reference · iofunc_devctl_default()](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_devctl_default.html)

The guest returned zero, which tells the caller the command succeeded. Restore the delegation to the default handler.

```console
$ python3 scripts/codelab.py repair 3
Restored step 3
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Step 4 — Move the current position during pread

Find the guard immediately before `ocb->offset = offset + count;`. Update the current position for every nonempty read, including positioned reads. Predict what `lseek(fd, 0, SEEK_CUR)` reports after a one-byte `pread()` at zero.

```diff
-    if (xtype != _IO_XTYPE_OFFSET)
+    if (1)
```

[Serial capture for step 4](../proofs/codelab/4-serial.log).

```console
$ python3 scripts/codelab.py step 4
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL position-preserved (value=1 errno=0) expected unchanged current position after pread
QX_EXIT 1
```

“Read from a file without moving the file pointer”. [QNX SDP 8.0 · C Library Reference · pread()](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/p/pread.html)

The guest observed current position one. Restore the guard so only an ordinary read advances it.

```console
$ python3 scripts/codelab.py repair 4
Restored step 4
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Step 5 — Skip the seek in a combined seek-and-read

Find `ref_seek()`. Return early when the combined seek has a zero receive ID (`rcvid`). The witness sends seek-to-EOF followed by read as one combine message. Predict what the read sees.

```diff
-    return iofunc_lseek_default(ctp, msg, ocb);
+    return ctp->rcvid == 0 ? EOK : iofunc_lseek_default(ctp, msg, ocb);
```

[Serial capture for step 5](../proofs/codelab/5-serial.log).

```console
$ python3 scripts/codelab.py step 5
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL combine-order (value=1 errno=0) expected seek to EOF before the read
QX_EXIT 1
```

“The resource manager library handles combine messages by presenting each component of the message to the appropriate handler routines.” [QNX SDP 8.0 · Writing a Resource Manager · Combine-message handling](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/combine_CombineMsgHandling.html)

The guest read one byte because the seek component never changed the offset. Restore the call for both standalone and combined seeks.

```console
$ python3 scripts/codelab.py repair 5
Restored step 5
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Step 6 — Return a byte for a zero-byte read

Find the assignment to `count`. Force it to one when the client asks for zero and the resource has data available. Predict the reply status and whether a reply byte changes.

```diff
-    size_t count = requested < available ? (size_t)requested : available;
+    size_t count = requested == 0 && available > 0 ? 1 : (requested < available ? (size_t)requested : available);
```

[Serial capture for step 6](../proofs/codelab/6-serial.log).

```console
$ python3 scripts/codelab.py step 6
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL zero-read (value=1 errno=0) expected zero status and no reply bytes
QX_EXIT 1
```

“If we had no data, as would be the case of a read of zero bytes, then we’d do a return `(_RESMGR_NPARTS(0))`.” [QNX SDP 8.0 · Writing a Resource Manager · Sample _IO_READ handler](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.resmgr/topic/read_write_Sample_IO_READ.html)

The guest reported one byte. Restore the count calculation so zero requested bytes produce a zero count and no reply vectors.

```console
$ python3 scripts/codelab.py repair 6
Restored step 6
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Step 7 — Leave an open-control-block slot marked in use

Find `release_ocb()`. Keep the library free call and remove its companion bookkeeping change. Predict whether a series of successful closes leaves room for the next open. Read the allocator’s limit before you look at the result.

```diff
-    --active_ocbs;
+    /* Leave the slot marked in use. */
```

[Serial capture for step 7](../proofs/codelab/7-serial.log).

```console
$ python3 scripts/codelab.py step 7
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
FAIL ocb-release (value=4 errno=23) reopen failed after successful open/close
QX_EXIT 1
```

“The `iofunc_close_ocb_default()` function detaches the OCB specified by `ocb`, and releases the memory associated with it.” The same page notes that a mount’s supplied `ocb_free()` callback is called here. [QNX SDP 8.0 · C Library Reference · iofunc_close_ocb_default()](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_close_ocb_default.html)

The witness completed four of its final reopen cycles before hitting errno 23 (`ENFILE` on this guest). Opens before this check, including the guest’s readback and earlier witness checks, also consume entries in the fixture’s 16-slot counter. Restore the decrement so a close returns the slot to the pool.

```console
$ python3 scripts/codelab.py repair 7
Restored step 7
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
```

## Confirm the repaired manager

All seven repairs restore the exact step 0 source. Run the baseline
again. Compare its guest exit code with each failure in your notes.
Find which checks are about bytes returned and which protect state
held between calls.

```console
$ python3 scripts/codelab.py step 0
QX-PROBE exit 0
RESULT: 2 finding(s), 0 ERROR, 0 WARN, 2 INFO
QNX witness
PASS read-access (value=-1 errno=9) expected EBADF after O_WRONLY open
PASS write-access (value=-1 errno=9) expected EBADF for a header-only write
PASS reply-bound (value=1 errno=0) expected byte count at most one
PASS unknown-xtype (value=-1 errno=89) expected ENOSYS for unrecognized xtype
PASS positioned-eof (value=0 errno=0) expected empty reply at reported EOF
PASS unknown-devctl (value=25 errno=25) expected ENOTTY for the fixture's unused command
PASS position-preserved (value=0 errno=0) expected unchanged current position after pread
PASS combine-order (value=0 errno=0) expected seek to EOF before the read
PASS zero-read (value=0 errno=0) expected zero status and no reply bytes
PASS ocb-release (value=32 errno=0) completed sequential open/close cycles
QX_EXIT 0
```

## Run PROBE on a pull request

PROBE exits 0 when it reports no ERROR, including scans with WARN or INFO. It exits 1 when it reports an ERROR and 2 for an invocation or input error. The native witness measures a different
part of correctness. A clean static check is the starting point for the
runtime checks you just ran.

Generate a SARIF report and read its version. The shell redirects the
report to a file, so the first command is silent on success.

```console
$ python3 -I qx_probe.py --format sarif build/codelab/manager.c > qx-probe.sarif
$ python3 -c 'import json; d = json.load(open("qx-probe.sarif")); print(d["version"])'
2.1.0
```

For this repository, put the following in
`.github/workflows/qx-codelab.yml` on a local branch. To verify the job locally, run its two `run` commands
in order from the clone root. The workflow recreates the
tutorial source on the runner before scanning it. In your own project,
keep `qx_probe.py` available at the checked-out revision and point the
scan at your checked-in resource manager sources. The scan step itself
gates the pull request job on the PROBE exit code.

```yaml
name: QX-PROBE resource manager
on: [pull_request]
permissions:
  contents: read
jobs:
  probe:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v6
        with:
          persist-credentials: false
      - run: python3 scripts/codelab.py write 'io.read = io.read64 = ref_read;'
      - run: python3 -I qx_probe.py --format sarif build/codelab/manager.c > qx-probe.sarif
```

The two shell commands above were replayed locally. For changed-file
scanning or integrating the SARIF report with annotations, see the
[PROBE CI guide](CI.md).

## Evidence and licence

The resource manager, witness and host checker are distributed under
[Apache-2.0](../LICENSE). The lab links the QNX 8.0 contracts used for its
checks. The [raw evidence directory](../proofs/codelab/README.md) records
the guest and capture method.
