# QEMU, pas un Pi · corrected control

"QEMU, pas un Pi", in this title and in the banner of the serial log, is French for "QEMU, not a Pi".

On 2 December 2026, `qcc -Vgcc_ntox86_64` built a minimal
[corrected thermal control](thermal-control.c) and the [control client](verify-corrected.c). The guest booted a minimal `mkifs`
image under x86-64 QEMU/TCG with networking off. The handler formats a
fixed temperature into the reply buffer. Its serial log records QNX
8.0.0, machine `x86pc`.

| Open mode | Open | Read result | Errno |
|---|---|---:|---:|
| Read only | Success | 5 bytes (`42.25`) | 0 |
| Write only | Success | −1 | 9 (`EBADF`) |

The control verified the corrected demo handler. The result is limited to
that executable on x86-64 QEMU. The actual Raspberry Pi driver and its
uncorrected behaviour were outside this run.
[Raw serial](corrected-serial.log) ·
[QNX iofunc_read_verify reference](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/i/iofunc_read_verify.html)
