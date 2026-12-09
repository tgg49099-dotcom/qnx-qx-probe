# GPIO test under QNX 8.0

Scope: two setup/cleanup cycles in one process, and two changes to the library.

File names in this folder are French: `avant` = before, `apres` = after, `mutex-seul` = mutex only, `brut` = raw, `code-retour` = exit code, `rejouer.sh` = replay script. The raw logs are archived as captured, in a container where these sources sat under `/work/preuve-gpio-qnx/`; their French words are translated in [README.md](README.md#replay).

## Build and scope

The public repository was cloned without a checkout. The replay extracts the library and its GPIO headers from commit `5ef8da369310182a9eaab72b9727082921432056`. One executable uses the original file, a second adds only `PTHREAD_MUTEX_INITIALIZER`, a third also adds `gpio_fd = -1` in the branch where `close()` succeeded, before releasing the mutex.

The server answers on `/dev/gpio/msg` to the `SET_SELECT` command that configures pin 17 as an output. Each variant runs two pairs of calls, `rpi_gpio_setup()` then `rpi_gpio_cleanup()`, in the same process. The server and the client use the real QNX calls.

## Replay command

```bash
cd proofs/gpio-reuse
./rejouer.sh /path/to/output
```

The script runs `qcc -Vgcc_ntox86_64`, assembles one static library per variant, then runs `mkqnximage --type=qemu --arch=x86_64 --build` and QEMU on a serial console with `-nic none`. The build folder and the temporary images are created under `/tmp`. `GPIO_AMONT` can point to an existing local clone, `QX_DEPOT` to the QX-PROBE clone and `QNX_ENV` to the environment script of the SDP. The argument is the folder where the logs are written.

QEMU command used from the temporary folder of the image:

```bash
qemu-system-x86_64 -smp 2 -cpu max -m 1G \
  -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
  -kernel output/ifs.bin -display none -serial stdio -monitor none -nic none
```

The script `cycles-qnx.sh` is started by the guest boot. `console.py` keeps the serial stream and stops QEMU at the end marker. A reference image served as the model for the boot options. The image used for the measurement was generated with the test executables.

## QX-PROBE

Run of `python3 qx_probe.py gpio-essai.c` (`gpio-essai.c` = the GPIO test server) with the Python file extracted from commit `ba726a8987a9b95e2dc55389de471be0a3d8156d`. Exit code recorded in `qx-probe.code-retour`, raw output in `qx-probe.brut.log`.

```text

RESULT: 0 finding(s), 0 ERROR, 0 WARN, 0 INFO
```

QX-PROBE exit code: `0`.

## Measurements on the target

The serial console identifies the target as `QNX noname 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`. Emulator used: QEMU 7.2.22.

| Variant | Cycle 1 (setup, cleanup) | Cycle 2 (setup, cleanup) | Client exit code |
| --- | --- | --- | --- |
| Before | `0, 0` | `-2, -5` | `1` |
| Mutex initializer only | `0, 0` | `-2, -5` | `1` |
| After both changes | `0, 0` | `0, 0` | `0` |

Mutex initializer only: **no measured effect**. For the "before" and mutex-only variants, the second cycle prints `Bad file descriptor` on `MsgSend` and on `close`. With the descriptor reset to `-1` after the close, the manager confirms one `SET_SELECT` command in each of the two cycles.

The original serial blocks are in `avant.brut.log`, `mutex-seul.brut.log` and `apres.brut.log`. `qemu.brut.log` also holds the boot and the end marker. The build commands as expanded by Bash, and their outputs, are in `compilation.brut.log`.

## Limits

The test covers emulated QNX 8.0 x86_64 and a manager reduced to one pin configuration. It covers two sequential cycles per process, the QNX messaging calls and the case where the earlier close succeeded. The physical Raspberry Pi GPIO, concurrent calls and the other GPIO operations are out of scope. The mutex measurement compares the results of these cycles.

The replay with the final sources confirmed all the exit codes and the three serial blocks. The delivered logs come from that replay.
