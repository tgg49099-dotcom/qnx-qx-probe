# QX020 evidence

QX-PROBE ran from a clean local clone at `faf8c09500a96d192678b75771faf1e743ff0587`.
The two C files came from `varghes/Raspberry-QNX` at
`043582a94ac94e8311ff7c845beb450a9a718f04`, checked out beside the clone.

The command ran once per screenshot.

```bash
python3 -I -B qx_probe.py ../Raspberry-QNX/Bsp_Rasp/src/hardware/devi/lib/{ps2api,ser8250}.c
```

Both runs produced byte-identical [raw output](QX020.txt), empty stderr and exit code 0.

```text
INFO  QX020  ../Raspberry-QNX/Bsp_Rasp/src/hardware/devi/lib/ps2api.c:131: InterruptAttach(): qcc 8.0 (aarch64le) compiled and linked a call in the 2026-11-30 check. QNX 8.0 no longer supports interrupt service routines (ISRs). Review migration to an interrupt service thread with InterruptAttachThread(). https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html
INFO  QX020  ../Raspberry-QNX/Bsp_Rasp/src/hardware/devi/lib/ps2api.c:158: InterruptAttach(): qcc 8.0 (aarch64le) compiled and linked a call in the 2026-11-30 check. QNX 8.0 no longer supports interrupt service routines (ISRs). Review migration to an interrupt service thread with InterruptAttachThread(). https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html
INFO  QX020  ../Raspberry-QNX/Bsp_Rasp/src/hardware/devi/lib/ser8250.c:506: InterruptAttach(): qcc 8.0 (aarch64le) compiled and linked a call in the 2026-11-30 check. QNX 8.0 no longer supports interrupt service routines (ISRs). Review migration to an interrupt service thread with InterruptAttachThread(). https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.migration/topic/kernel.html

RESULT: 3 finding(s), 0 ERROR, 0 WARN
```

The screenshots used headless Chromium 159.0.8154.6 with `--no-sandbox`. Regular and bold DejaVu Sans Mono loaded before capture. The terminal text was checked against the raw output, and the framing was inspected.

| File | Dimensions | SHA-256 |
|---|---:|---|
| [Raw output](QX020.txt) | — | `aa40cf85d2ae2d9cadb95ee29610ba2177e779693029fe4c60d22c9bb63ad243` |
| [Devpost gallery](../media/devpost/gallery-qx020.png) | 1698 × 1132 | `b534af271088b6a383f7f85d25f88f67ecad209e364a8c1c5236e7eab188165f` |
| [Shot C-P5](../media/qx020-c-p5.png) | 1920 × 1080 | `3944449430654398d77c29845fac7159ad1a5ead6b45d1be43216bb32f498ebd` |
