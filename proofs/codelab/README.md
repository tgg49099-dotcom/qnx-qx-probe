# Codelab target evidence

These are raw serial captures from QNX OS 8.0.0 x86-64 under QEMU TCG on
2026-12-01. The guest used an SDP 8.0 IFS with serial output and networking
disabled. Case 0 reads the endpoint with `cat` and runs the witness on the
completed starter. Cases 1–7 each change one source line and run the same
witness on a fresh instance. Files are named by tutorial step.

The transcript reader normalizes line endings, checks the guest identity and
completion marker, and displays the actual text-mode witness lines and its
exit status. The SDK route compares the new excerpts with these captures.
The reports include one check per contract. The failing case number lives
in the filename, outside the capture. The archived bytes include boot
messages and serial control characters.
