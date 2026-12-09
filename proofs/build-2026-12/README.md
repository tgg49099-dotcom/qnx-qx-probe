# December 2026 build logs

Raw logs from building the rewritten control example and the other examples with the QNX SDP 8.0 toolchain
(`qcc -Vgcc_ntox86_64` and `qcc -Vgcc_ntoaarch64le`), and from one boot of the x86_64 image under QEMU.
See `docs/QNX8-PROOF.md` for what each file proves.

These logs are kept exactly as captured. They were produced in a disposable container where a clone of this
repository lived under `/work/tmp/v2-01/`; paths starting with `/work/` refer to that clone, not to anything a
reader needs. No QNX SDK file and no binary is stored in this repository: only the logs, the SHA-256 of the
binaries we built, and our own scripts. The logs describe our own example code; they contain no measurement of
QNX itself.
