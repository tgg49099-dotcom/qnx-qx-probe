"""Serve the judge page and run the same checker as the CLI on loopback."""
import argparse
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from qx_probe import analyse_sources, demo_cases, replay_logs, to_json


class Page(BaseHTTPRequestHandler):
    timeout = 5

    def reply(self, body, content_type, status=200):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def json_reply(self, value, status=200):
        self.reply(json.dumps(value).encode(), "application/json", status)

    def trusted_host(self):
        return self.headers.get("Host") == f"127.0.0.1:{self.server.server_port}"

    def do_GET(self):
        if not self.trusted_host():
            self.send_error(403)
        elif self.path == "/":
            self.reply((ROOT / "demo/index.html").read_bytes(), "text/html; charset=utf-8")
        elif self.path == "/data":
            self.json_reply({
                "examples": [(title, source) for title, _, source in demo_cases(ROOT)],
                "logs": list(replay_logs(ROOT)),
            })
        else:
            self.send_error(404)

    def do_POST(self):
        if not self.trusted_host():
            self.send_error(403)
            return
        if self.path != "/analyze" or self.headers.get("Content-Type") != "application/json":
            self.send_error(415)
            return
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 262144:
                raise ValueError
            source = json.loads(self.rfile.read(size))["source"]
            if not isinstance(source, str):
                raise ValueError
        except (ValueError, KeyError, TypeError):
            self.json_reply({"error": "Provide C source in a JSON request up to 256 KiB."}, 400)
            return
        self.reply(to_json(analyse_sources([("source.c", source)])).encode(), "application/json")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    try:
        server = HTTPServer(("127.0.0.1", args.port), Page)
    except OSError:
        sys.exit(f"Cannot listen on 127.0.0.1 port {args.port} (already in use?). "
                 f"Pick a free port with --port, for example: python3 -B demo/serve.py --port {args.port + 1}")
    with server:
        print(f"http://127.0.0.1:{server.server_port}/", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
