# Archived QNX target serial captures

Both captures are from the QNX 8.0 x86-64 QEMU interrupt witness on
2026-12-01 UTC. The filenames carry the original capture timestamps.

| Capture | Recorded evidence |
|---|---|
| [08:38:50 UTC](2026-12-01T083850Z-x86_64-serial.log) | Boot attempt stopped before either API result. |
| [08:39:32 UTC](2026-12-01T083932Z-x86_64-serial.log) | The witness reported both API results and completion. The console also recorded a missing library during startup. |

The serial files preserve the original bytes. The CLI and page filter
terminal controls for display. The captures cover the interrupt APIs.
The rpi-thermal before/after target evidence was not run.

Use the same UTC timestamp prefix and `-serial.log` suffix for future
captures in `proofs/rpi-thermal/`. Replay discovers both directories.
