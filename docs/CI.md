# QX-PROBE in continuous integration

QX-PROBE prints a human-readable report by default. For a CI chain it also
speaks two machine formats, with **the same findings and the same exit code**
(`0` = no ERROR, `1` = at least one ERROR, `2` = invocation or input error):

```console
$ python3 -I qx_probe.py --format json  src/*.c > qx-probe.json
$ python3 -I qx_probe.py --format sarif src/*.c > qx-probe.sarif
```

Every finding carries the **line of the source file** it is about (the call
to `resmgr_attach()`, the definition of the read handler, the
`iofunc_func_init()` call...), so an editor or a code-review tool can jump
to it.

## SARIF 2.1.0: findings as annotations on the pull request

SARIF is the OASIS standard read by GitHub code scanning, GitLab, Azure
DevOps and the SARIF viewers of VS Code and Visual Studio. The output is
validated against the official OASIS SARIF 2.1.0 JSON schema (35 results on
`examples/*.c` and the test fixture: valid; the same document with
`"version": "2.0"` is rejected). The check is run with `jsonschema` outside
this repository, which keeps the tool itself dependency-free; what runs here
is the structural check of `tests/test_output_formats.py`.

Each rule of the SARIF document carries its **title** (the heading of
[RULES.md](../RULES.md), e.g. `QX004: the iofunc_*_verify() access gate is
missing`), its default level, and a **help link that opens that rule** in
RULES.md, with its official QNX 8.0 quotation. Before version 1.2.2 the
title was the bare code and the link ended in `#qx004`, an anchor RULES.md
does not have, so it opened the top of the page;
`tests/test_output_formats.py` now checks every title and every anchor.

A minimal GitHub Actions job, for a repository that contains QNX resource
managers (copy `qx_probe.py` into it, or fetch it at a pinned commit):

```yaml
name: qx-probe
on: [push, pull_request]
permissions:
  contents: read
  security-events: write      # needed to upload SARIF
jobs:
  lint:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: QX-PROBE (QNX 8.0 resource-manager protocol)
        run: python3 -I qx_probe.py --format sarif src/*.c > qx-probe.sarif
        continue-on-error: true   # let the upload run; the annotations show the findings
      - uses: github/codeql-action/upload-sarif@v4
        with:
          sarif_file: qx-probe.sarif
          category: qx-probe
```

To make the job fail on an actionable finding instead, drop
`continue-on-error` and keep the exit code as the gate.

This workflow is an example for your project: it is **not run** in this
repository, and it has not been measured on GitHub. What is measured here is
the SARIF document itself (`tests/test_output_formats.py`, and the schema
check above).

## Pull request composite action

Run the repository's [composite action](../action.yml) in a `pull_request`
workflow with Python on `PATH` and a checkout using `fetch-depth: 0`.
Use `permissions: contents: read` and disable persisted checkout credentials.
The scan reads the changed C blobs from the PR head and writes
`qx-probe.sarif` in the workspace. Its `sarif` output is the relative path
for a subsequent artifact or code scanning step. Findings remain in the
report and do not fail the action. Keep the workflow on the ordinary
`pull_request` event when scanning contributions.

The [offline CI matrix](../.github/workflows/ci.yml) uses the standard-library
test runner. Windows runs the Python checks and skips the POSIX shell fixtures.
