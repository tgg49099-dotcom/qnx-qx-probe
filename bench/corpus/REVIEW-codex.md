# Codex review of the QNX b1 corpus

Reviewed 2026-12-01 against QNX SDP 8.0. The historical sources are checked
against the 8.0 reference as a benchmark, with no inference about the runtime
behavior of either release. A second, blind review is pending. The manifest
identifies the exact source of each location below.

## Reference sentences

- R (QX004 read). “All read handlers should start with a call to
  `iofunc_read_verify()` and proceed only if it returns EOK.” [QNX reference](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html#Description)
- W (QX004 write). “All write handlers should start with a call to
  `iofunc_write_verify()` and proceed only if it returns EOK.” [QNX reference](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_write_verify.html#Description)
- D (QX006). The description says that `dispatch_block()` calls `MsgReceive()`
  while waiting for an event registered through an attach function.
  The example then calls `dispatch_handler()`. [QNX reference](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/d/dispatch_block.html#Description)

## Both errors, passes 1–3

### QX004 ERROR · rpi-thermal/rpi_thermal.c:465 · Confirmed in source (R)

`thermal_io_funcs.read` selects `resmgr_read`, which accepts an iofunc OCB.\
The handler checks size and offset and reads the sensor without performing the documented verification. Previously documented. Target behavior unverified in b1.

### QX004 ERROR · openqnx/trunk/services/syslogd/syslogd.c:1456 · Confirmed in source (W)

The QNX-specific setup uses the default iofunc tables and replaces the write slot with `io_write`.\
The handler processes the message without performing the documented verification. Previously documented in the historical benchmark. Target behavior unverified in b1.

## Thirteen warnings, pass 1

All refer to the following source paths under `openqnx/trunk/services/system/`.
For each, the warning was literally correct about the file and false as an
indication of a missing program-level loop. `proc/main.c` initializes dispatch
before the subsystem registrations and ends in `message_start()`.
`proc/message.c:29` supplies both dispatch callbacks and starts the thread
pool on the same `dpp` used by the registrations. Including these units in
the shared `procnto` group cleared every QX006 in passes 2 and 3.

### QX006 WARN · pathmgr/devmem.c:709 · False positive (D)

The file registers the memory resource and shared-memory namespace on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/devnull.c:131 · False positive (D)

The file registers the null device on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/devstd.c:136 · False positive (D)

The file registers the standard-stream path supplied by its descriptor on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/devtext.c:180 · False positive (D)

The file registers the text console on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/devtty.c:129 · False positive (D)

The file registers the terminal device on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/devzero.c:190 · False positive (D)

The file registers the zero device on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/imagefs.c:887 · False positive (D)

The file registers an image-filesystem mount endpoint on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/namedsem.c:689 · False positive (D)

The file registers semaphore endpoints on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/pathmgr_init.c:164 · False positive (D)

The file registers the root pathname entry on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · pathmgr/procfs.c:2145 · False positive (D)

The file registers the process filesystem and attaches its pulse callback on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · apmgr/apmgr_init.c:154 · False positive (D)

The file registers the partition manager directory on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · apmgr/apmmgr_init.c:168 · False positive (D)

The file registers the memory-partition manager entry on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.

### QX006 WARN · apmgr/apsmgr_init.c:157 · False positive (D)

The file registers the scheduling-partition manager entry on the shared `dpp`.\
`proc/message.c` supplies the blocking callback for that handle.
