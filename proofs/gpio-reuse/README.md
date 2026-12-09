# GPIO descriptor reuse on QNX 8.0 under QEMU

The test uses the GPIO client library from [ros2-multi-imu-demo at 5ef8da3](https://gitlab.com/qnx/projects/ros2-multi-imu-demo/-/commit/5ef8da369310182a9eaab72b9727082921432056). GitLab returned the commit and the original source without authentication. The SHA-256 of the downloaded `src/common/rpi_gpio/rpi_gpio.c` matched the local Git blob (`f7a8ab1cf93b7bd1ab8d23e7b056c07b9b58e88841d037edb31b18dbc64abd78`).

## Method

The client calls `rpi_gpio_setup(17, GPIO_OUT)` and `rpi_gpio_cleanup()` twice in one process. A reduced QNX resource manager serves `/dev/gpio/msg` and accepts `SET_SELECT` for pin 17 as output. The descriptor-only variant preserves the original mutex declaration and assigns `gpio_fd = -1` after a successful `close()`, before unlocking the mutex. The tests cover sequential reuse in QNX 8.0.0 x86-64 under QEMU 7.2.22.

## QEMU results

| Variant | Cycle 1 (setup, cleanup) | Cycle 2 (setup, cleanup) | Client exit code |
| --- | --- | --- | ---: |
| Original | `0, 0` | `-2, -5` | 1 |
| Mutex initializer only | `0, 0` | `-2, -5` | 1 |
| Descriptor reset only | `0, 0` | `0, 0` | 0 |
| Both changes | `0, 0` | `0, 0` | 0 |

The original and mutex-only variants logged `Bad file descriptor` in the second cycle. The server recorded one successful `SET_SELECT` in each cycle of the descriptor-only variant. Its [raw serial excerpt](rejeu-v3/fd-seul.brut.log) comes from the [full console capture](rejeu-v3/qemu.brut.log).

The initial host-side validator rejected the capture because its expected results still listed three variants. The updated validator accepted the original serial stream and reproduced all four excerpts byte for byte.

## Source scan

Both revisions of QX-PROBE scanned the unmodified upstream `rpi_gpio.c`.

| Revision | Findings | Exit code |
| --- | ---: | ---: |
| `ba726a8` | 0 | 0 |
| `e46ad89` | 0 | 0 |

## Replay

The file names are French: `rejouer.sh` is the replay script and `rejeu-v3/` holds the third replay (`avant` = before, `apres` = after, `seul` = only, `fd-seul` = descriptor reset only, `brut` = raw, `code-retour` = exit code). The sources keep French names too: `gpio-essai.c` = GPIO test server, `deux-cycles.c` = two-cycle client, `preparer.py` = prepares the four variants, `cycles-qnx.sh` = guest script. The raw logs are archived as captured and are not rewritten. Their French words: `gestionnaire: pr&ecirc;t` = manager: ready, `gestionnaire` = manager, `retour` = exit code, `fin` = end, `essai` = test. The `*.brut.log` files were captured in a container where this folder's sources sat under `/work/preuve-gpio-qnx/` (`preuve` = proof); the `/tmp/preuve-gpio-qnx.*` paths are the temporary build folder.

With QNX SDP 8.0 and QEMU installed, run `./rejouer.sh /path/to/output` from this directory. The script uses the Git objects for the two QX-PROBE revisions, builds the four variants with `qcc -Vgcc_ntox86_64`, builds the guest image with `mkqnximage`, and boots it with networking disabled. Set `GPIO_AMONT` to an existing upstream clone for an offline replay. Set `QNX_ENV` if the SDP environment script is outside `/opt/qnx800`.

The original three-variant captures and their report, [UPSTREAM-FIX.md](UPSTREAM-FIX.md), are at the top level. The original `qx-probe.brut.log` records a scan of the reduced test server. The captures in `rejeu-v3/` record the four-variant run and the two scans of the upstream client.
