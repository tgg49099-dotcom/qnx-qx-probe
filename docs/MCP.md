# QX-PROBE over MCP

The official specification was consulted on 29 November 2026. Its
[latest](https://modelcontextprotocol.io/specification/latest) link pointed
to the [2026-07-28 revision](https://modelcontextprotocol.io/specification/2026-07-28).
The server supports [request-based discovery](https://modelcontextprotocol.io/specification/2026-07-28/server/discover)
and [initialization for earlier clients](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle)
over [stdio](https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/stdio).

Run from the repository with Python 3 on a POSIX system supporting `O_NOFOLLOW`.

```sh
python3 -I -B qx_probe_mcp.py --root ./examples
python3 scripts/mcp-selftest.py
```

An MCP client starts the first command as a subprocess. The server
exchanges one UTF-8 JSON-RPC message per line. The self-test prints requests
and responses and exits with code 0 when all checks pass.

| Tool | Input |
| --- | --- |
| `probe_source` | `source` contains C code and `filename` supplies an optional name for diagnostics. |
| `probe_files` | `paths` contains 1 to 16 relative paths to `.c` or `.h` files analyzed together. |
| `explain_rule` | `code` supplies the rule identifier, such as `QX005`. |

The server performs read-only static analysis without network access. Each
source is limited to 256 KiB and each process accepts up to 120 tool calls
per minute. `probe_files` opens regular files under `--root` and rejects
symbolic links. The default root is the working directory. Choose a root
containing sources the client is authorized to read and process.

[Recorded session and before/after excerpt](mcp-session/README.md).
