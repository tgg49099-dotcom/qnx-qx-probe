"""Retrieve QX-PROBE findings through MCP for failed submissions."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

BENCH = Path(__file__).resolve().parent
ROOT = BENCH.parents[1]


def probe(source):
    def message(method, params, request_id=None):
        data = {"jsonrpc": "2.0", "method": method, "params": params}
        if request_id is not None:
            data["id"] = request_id
        return json.dumps(data)

    requests = [
        message("initialize", {"protocolVersion": "2025-11-25", "capabilities": {},
                               "clientInfo": {"name": "ai-bench", "version": "1"}}, 1),
        message("notifications/initialized", {}),
        message("tools/call", {"name": "probe_files",
                               "arguments": {"paths": [str(source.relative_to(ROOT))]}}, 2),
    ]
    reply = subprocess.run(
        [sys.executable, "-I", str(ROOT / "qx_probe_mcp.py"), "--root", str(ROOT)],
        input="\n".join(requests) + "\n", capture_output=True, text=True, timeout=30, check=True,
    )
    responses = [json.loads(line) for line in reply.stdout.splitlines()]
    result = next(response["result"] for response in responses if response["id"] == 2)
    if result["isError"]:
        raise RuntimeError(result["content"])
    return result["structuredContent"], requests, responses


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("--ai")
    parser.add_argument("--round", type=int, choices=[1, 2], default=1)
    args = parser.parse_args()
    verdicts = json.loads(args.results.read_text())["verdicts"]
    previous = "first" if args.round == 1 else "round-1"
    for row in verdicts:
        if row["arm"] != previous or row["failed"] is not True:
            continue
        ai, specimen = row["ai"], row["specimen"]
        if args.ai and ai != args.ai:
            continue
        if not (BENCH / "prompts" / f"{specimen}.txt").is_file() or "/" in ai or ai in {".", ".."}:
            parser.error("Unexpected submission ID")
        folder = BENCH / "revisions" / ai / specimen
        source = (BENCH / "drafts" / ai / f"{specimen}.c" if args.round == 1
                  else folder / "round-1.c")
        digest = hashlib.sha256(source.read_bytes()).hexdigest()
        if digest != row["sha256"]:
            parser.error(f"Source changed since judging: {source}")
        result, requests, responses = probe(source)
        folder.mkdir(parents=True, exist_ok=True)
        record = {"source_sha256": digest, "probe": result,
                  "requests": [json.loads(request) for request in requests], "responses": responses}
        with (folder / f"round-{args.round}.mcp.json").open("x") as stream:
            json.dump(record, stream, indent=2)
            stream.write("\n")
        print(f"{ai}/{specimen}: {', '.join(f['code'] for f in result['findings']) or 'no findings'}")


if __name__ == "__main__":
    main()
