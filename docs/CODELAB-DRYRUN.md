# Codelab dry run · 2026-12-01 UTC

I first read the fixed command list in `scripts/check-codelab.sh` and ran it
against two fresh clones. It checked the 20 console blocks, the seven
one-line edits and the two workflow commands in both modes. The Markdown
supplied expected text for comparison.

I then used two different empty directories and followed `CODELAB.md` by
hand from the clone step through writing the workflow on a local branch.
I used the tutorial and the files it explicitly asked me to open. I used the
committed local snapshot `2668643` as `QX_CODELAB_REPO`. Both runs took place
in the same Linux atelier. The walkthrough was performed by the author.

| Route | UTC start | UTC finish | Elapsed |
| --- | --- | --- | --- |
| Read-through with QNX SDP 8.0 and x86-64 QEMU TCG | 18:25:57 | 18:30:29 | 4 min 32 s |
| Python replay after the read-through, with the archived serial captures | 18:28:13 | 18:29:08 | 55 s |

These are elapsed times on the prepared host, including checkout and local
workflow verification. The SDK clock includes following the text and all nine
guest runs. The Python clock measures the repeated commands, after the
operator had read the material. The runs overlapped. SDK installation and
licence provisioning were already complete. The requested 30–40 minute
reading duration has yet to be demonstrated with a first-time learner.

The correct manager passed all ten witness checks at the beginning and after
the last repair. Each changed file returned host exit 0 and produced the
expected single witness failure with guest exit 1. The SARIF version was
`2.1.0` on both paths. I saved the workflow to a local branch in each clone
and ran its two shell commands there.

## Clarifications made after following the text

| Where I had to infer something | Change |
| --- | --- |
| Step 0 called the boot artifact an IFS without expanding the name. | The text now names the initial filesystem image, its build tool and the guest readback. |
| The diffs looked like edits to apply by hand before running the step. | The tutorial gives the generated file’s path and says to let the command make the edit, then reopen the file to inspect it. |
| Step 5 referred to a reply ID. | The text now identifies the receive ID and names the exact `rcvid` field. |
| The limit of 16 open slots and the four successful reopen cycles looked unrelated. | The text points to opens that occur before the final check, including the guest readback and earlier witness checks. |
| The workflow example left local verification implicit. | The text gives the checkout location, local branch destination and order for replaying the two shell commands. |
