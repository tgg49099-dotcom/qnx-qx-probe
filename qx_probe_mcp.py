"""Read-only QX-PROBE MCP server over stdio. See docs/MCP.md."""
from __future__ import annotations

import argparse
from collections import deque
import json
import os
from pathlib import Path
import re
import stat
import sys
from time import monotonic

# Keep the server read-only even when launched without Python's -B option.
sys.dont_write_bytecode = True
# Python -I excludes the script directory.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import qx_probe as probe

CURRENT = "2026-07-28"
LEGACY = ("2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05")
META = "io.modelcontextprotocol/"
SERVER = {"name": "qx-probe", "version": probe.TOOL_VERSION}
CAPABILITIES = {"tools": {"listChanged": False}}
RULES = Path(__file__).resolve().with_name("RULES.md")
MAX_SOURCE = 256 * 1024
MAX_FILES = 16
MAX_FRAME = 2 * 1024 * 1024
MAX_CALLS_PER_MINUTE = 120

STRING = {"type": "string"}
INPUTS = {
    "probe_source": (
        "Analyse one C translation unit supplied as text.",
        {"source": {"type": "string", "maxLength": MAX_SOURCE}, "filename": STRING},
        ["source"],
    ),
    "probe_files": (
        "Analyse C source and header files together, relative to the configured root.",
        {"paths": {"type": "array", "items": STRING, "minItems": 1, "maxItems": MAX_FILES}},
        ["paths"],
    ),
    "explain_rule": (
        "Return the rule text, citations and links for a QX-PROBE rule.",
        {"code": {"type": "string", "enum": list(probe.RULE_HEADINGS)}},
        ["code"],
    ),
}
TOOLS = [
    {"name": name, "description": description,
     "inputSchema": {"type": "object", "properties": properties, "required": required,
                     "additionalProperties": False},
     "annotations": {"readOnlyHint": True, "openWorldHint": False}}
    for name, (description, properties, required) in INPUTS.items()
]


class RpcError(Exception):
    def __init__(self, code, message, data=None):
        super().__init__(message)
        self.code = code
        self.data = data


def read_source(root, name):
    path = Path(name)
    if (path.is_absolute() or ".." in path.parts or
            path.suffix.lower() not in {".c", ".h"}):
        raise ValueError("Use a relative .c or .h path under the configured root.")

    # Open each component relative to the directory already opened. This
    # refuses symlinks even when a component changes during the request.
    opened = []
    try:
        opened.append(os.open(root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW))
        for part in path.parts[:-1]:
            opened.append(os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
                                  dir_fd=opened[-1]))
        fd = os.open(path.name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK,
                     dir_fd=opened[-1])
        with os.fdopen(fd, "rb") as stream:
            if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
                raise ValueError("Only regular source files are supported.")
            raw = stream.read(MAX_SOURCE + 1)
            if len(raw) > MAX_SOURCE:
                raise ValueError("Each source file is limited to 256 KiB.")
            return raw.decode("utf-8", errors="replace")
    finally:
        for fd in reversed(opened):
            os.close(fd)


def tool_result(name, args, root):
    _, properties, required = INPUTS[name]
    try:
        if set(args) - properties.keys() or set(required) - args.keys():
            raise ValueError("Arguments must match the tool's input schema.")
        if name == "probe_source":
            source = args["source"]
            filename = args.get("filename", "source.c")
            if (not isinstance(source, str) or len(source.encode("utf-8")) > MAX_SOURCE
                    or not isinstance(filename, str) or not filename.isprintable()
                    or len(filename) > 255 or ":" in filename):
                raise ValueError("Supply UTF-8 source up to 256 KiB and a printable filename label.")
            data = json.loads(probe.to_json(probe.analyse_sources([(filename, source)])))
        elif name == "probe_files":
            paths = args["paths"]
            if (not isinstance(paths, list) or not 1 <= len(paths) <= MAX_FILES
                    or any(not isinstance(p, str) or not p.isprintable() or ":" in p for p in paths)):
                raise ValueError("Supply 1 to 16 printable, relative source paths.")
            names = dict.fromkeys(Path(p).as_posix() for p in paths)
            sources = [(p, read_source(root, p)) for p in names]
            data = json.loads(probe.to_json(probe.analyse_sources(sources)))
        else:
            code = args["code"]
            if not isinstance(code, str) or code not in probe.RULE_HEADINGS:
                raise ValueError("Use a rule code listed by explain_rule.")
            heading = probe.RULE_HEADINGS[code]
            sections = re.split(r"^## ", RULES.read_text(encoding="utf-8"), flags=re.M)
            section = next((s for s in sections if s.startswith(heading + "\n")), None)
            if section is None:
                raise ValueError("The requested rule documentation is unavailable.")
            data = {"code": code, "title": probe.rule_title(code),
                    "url": f"{probe.RULES_URL}#{probe.github_anchor(heading)}",
                    "markdown": section.partition("\n")[2].strip()}
    except OSError:
        return {"isError": True, "content": [
            {"type": "text", "text": "Could not read the requested source or rule documentation."}]}
    except ValueError as exc:
        message = str(exc) if type(exc) is ValueError else "Invalid UTF-8 text."
        return {"isError": True, "content": [{"type": "text", "text": message}]}
    return {"structuredContent": data, "isError": False,
            "content": [{"type": "text", "text": json.dumps(data, ensure_ascii=True)}]}


class Server:
    def __init__(self, root):
        self.root = root
        self.legacy_version = None
        self.ready = False
        self.tool_calls: deque[float] = deque()

    def dispatch(self, method, params):
        meta = params.get("_meta", {})
        if not isinstance(meta, dict):
            raise RpcError(-32602, "Invalid metadata")
        version = meta.get(META + "protocolVersion")
        if method == "initialize" and META + "protocolVersion" not in meta:
            requested = params.get("protocolVersion")
            info = params.get("clientInfo")
            if (not isinstance(requested, str) or not isinstance(params.get("capabilities"), dict)
                    or not isinstance(info, dict) or
                    not all(isinstance(info.get(key), str) for key in ("name", "version"))
                    or self.legacy_version):
                raise RpcError(-32602, "Invalid initialization")
            self.legacy_version = requested if requested in LEGACY else LEGACY[0]
            return {"protocolVersion": self.legacy_version,
                    "capabilities": CAPABILITIES, "serverInfo": SERVER}

        modern = META + "protocolVersion" in meta or method == "server/discover"
        if modern:
            if not isinstance(version, str) or not isinstance(meta.get(META + "clientCapabilities"), dict):
                raise RpcError(-32602, "Missing or invalid MCP request metadata")
            if version != CURRENT:
                raise RpcError(-32022, "Unsupported protocol version",
                               {"supported": [CURRENT, *LEGACY], "requested": version})
        elif not self.legacy_version:
            raise RpcError(-32602, "Missing MCP metadata or initialization")
        elif not self.ready and method != "ping":
            raise RpcError(-32000, "Server initialization incomplete")

        if method == "server/discover":
            result = {"supportedVersions": [CURRENT, *LEGACY], "capabilities": CAPABILITIES}
        elif method == "ping":
            result = {}
        elif method == "tools/list":
            if "cursor" in params:
                raise RpcError(-32602, "Invalid cursor")
            result = {"tools": TOOLS}
        elif method == "tools/call":
            name, args = params.get("name"), params.get("arguments", {})
            if not isinstance(name, str) or name not in INPUTS or not isinstance(args, dict):
                raise RpcError(-32602, "Unknown tool or malformed tool call")
            now = monotonic()
            while self.tool_calls and self.tool_calls[0] <= now - 60:
                self.tool_calls.popleft()
            if len(self.tool_calls) >= MAX_CALLS_PER_MINUTE:
                result = {"isError": True, "content": [
                    {"type": "text", "text": "Tool call limit reached. Wait before retrying."}]}
            else:
                self.tool_calls.append(now)
                result = tool_result(name, args, self.root)
            if self.legacy_version in {"2025-03-26", "2024-11-05"} and not modern:
                result.pop("structuredContent", None)
        else:
            raise RpcError(-32601, "Method not found")

        if modern:
            result.update(resultType="complete", _meta={META + "serverInfo": SERVER})
        return result

    def receive(self, message):
        request_id = None
        try:
            if (not isinstance(message, dict) or message.get("jsonrpc") != "2.0"
                    or not isinstance(message.get("method"), str)):
                raise RpcError(-32600, "Invalid request")
            method = message["method"]
            params = message.get("params", {})
            if "id" not in message:
                if method == "notifications/initialized" and self.legacy_version and isinstance(params, dict):
                    self.ready = True
                return None
            request_id = message["id"]
            if type(request_id) not in (str, int):
                request_id = None
                raise RpcError(-32600, "Invalid request ID")
            if not isinstance(params, dict):
                raise RpcError(-32602, "Invalid params")
            return {"jsonrpc": "2.0", "id": request_id, "result": self.dispatch(method, params)}
        except RpcError as exc:
            return error_response(request_id, exc.code, str(exc), exc.data)
        except Exception:
            return error_response(request_id, -32603, "Internal error")


def error_response(request_id, code, message, data=None):
    error = {"code": code, "message": message}
    if data is not None:
        error["data"] = data
    return {"jsonrpc": "2.0", "id": request_id, "error": error}


def reject_constant(_value):
    raise ValueError("Invalid JSON constant")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path.cwd(), help="Root for probe_files (default: cwd)")
    root = parser.parse_args().root.resolve()
    if not root.is_dir():
        parser.error("--root must be a directory")
    server = Server(root)
    stream = sys.stdin.buffer
    while line := stream.readline(MAX_FRAME + 1):
        if len(line) > MAX_FRAME:
            while line and not line.endswith(b"\n"):
                line = stream.readline(MAX_FRAME + 1)
            reply = error_response(None, -32700, "Message too large")
        else:
            try:
                message = json.loads(line.decode("utf-8"), parse_constant=reject_constant)
            except (ValueError, RecursionError):
                reply = error_response(None, -32700, "Parse error")
            else:
                reply = server.receive(message)
        if reply is not None:
            print(json.dumps(reply, ensure_ascii=True), flush=True)


if __name__ == "__main__":
    main()
