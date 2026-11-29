#!/usr/bin/env python3
"""Replay and check QX-PROBE MCP exchanges using the real stdio subprocess."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


PROJECT = Path(__file__).resolve().parents[1]
LEGACY = "2025-11-25"
CURRENT = "2026-07-28"


def request(id, method, **params):
    return {"jsonrpc": "2.0", "id": id, "method": method, "params": params}


def call(id, name, **arguments):
    return request(id, "tools/call", name=name, arguments=arguments)


def replay(root, messages):
    lines = [json.dumps(message) for message in messages]
    run = subprocess.run(
        [sys.executable, "-I", "-B", str(PROJECT / "qx_probe_mcp.py"), "--root", str(root)],
        input="\n".join(lines) + "\n", encoding="utf-8", capture_output=True, timeout=20,
    )
    output = iter(run.stdout.splitlines())
    replies = {}
    for message, line in zip(messages, lines):
        print(">>", line)
        if "id" in message:
            reply = next(output, "")
            print("<<", reply)
            parsed = json.loads(reply)
            assert parsed["jsonrpc"] == "2.0" and parsed["id"] == message["id"], parsed
            replies[message["id"]] = parsed
    assert not list(output), "Unexpected extra output on stdout"
    assert run.returncode == 0 and not run.stderr, (run.returncode, run.stderr)
    return replies


def main():
    source = 'void demo(void) { resmgr_attach(dpp, attr, "dev/qx-demo", 0, 0, c, i, h); }'
    with TemporaryDirectory() as directory:
        root = Path(directory)
        (root / "relative.c").write_text(source, encoding="utf-8")
        (root / "shared.h").write_text("/* Project header. */\n", encoding="utf-8")
        (root / "link.c").symlink_to(root / "relative.c")
        replies = replay(root, [
            request(1, "initialize", protocolVersion=LEGACY, capabilities={},
                    clientInfo={"name": "qx-selftest", "version": "1"}),
            {"jsonrpc": "2.0", "method": "notifications/initialized"},
            request(2, "tools/list"),
            call(3, "probe_source", source=source),
            call(4, "probe_files", paths=["relative.c", "shared.h"]),
            call(5, "explain_rule", code="QX005"),
            call(6, "probe_source", source=source.replace('"dev/', '"/dev/')),
            call(7, "probe_files", paths=["../relative.c"]),
            call(8, "probe_files", paths=["link.c"]),
            call(9, "unknown"),
        ])
        assert replies[1]["result"]["protocolVersion"] == LEGACY
        tools = replies[2]["result"]["tools"]
        assert {item["name"] for item in tools} == {"probe_source", "probe_files", "explain_rule"}
        assert all(item["annotations"]["readOnlyHint"] for item in tools)
        for id in (3, 4, 5, 6):
            result = replies[id]["result"]
            assert not result["isError"]
            assert json.loads(result["content"][0]["text"]) == result["structuredContent"]
        for id in (3, 4):
            findings = replies[id]["result"]["structuredContent"]["findings"]
            assert sum(item["code"] == "QX005" for item in findings) == 1
        rule = replies[5]["result"]["structuredContent"]
        assert rule["code"] == "QX005" and "https://www.qnx.com/" in rule["markdown"]
        assert all(item["code"] != "QX005"
                   for item in replies[6]["result"]["structuredContent"]["findings"])
        assert replies[7]["result"]["isError"] and replies[8]["result"]["isError"]
        assert replies[9]["error"]["code"] == -32602
        assert (root / "relative.c").read_text(encoding="utf-8") == source

        meta = {"io.modelcontextprotocol/protocolVersion": CURRENT,
                "io.modelcontextprotocol/clientCapabilities": {}}
        wrong = {**meta, "io.modelcontextprotocol/protocolVersion": "1900-01-01"}
        replies = replay(root, [
            request(1, "server/discover", _meta=meta),
            request(2, "tools/list", _meta=meta),
            request(3, "tools/call", _meta=meta, name="explain_rule", arguments={"code": "QX005"}),
            request(4, "tools/list", _meta=wrong),
            request(5, "tools/list"),
        ])
        assert CURRENT in replies[1]["result"]["supportedVersions"]
        assert replies[2]["result"]["tools"] == tools
        assert replies[3]["result"]["structuredContent"] == rule
        for id in (1, 2, 3):
            assert replies[id]["result"]["resultType"] == "complete"
        assert replies[4]["error"]["code"] == -32022
        assert replies[5]["error"]["code"] == -32602
    print("MCP self-test OK")


if __name__ == "__main__":
    main()
