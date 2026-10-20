"""Read-only localhost dashboard. No game process is launched or controlled."""
import argparse
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


def read_snapshot(path):
    # Bound input even though the producer is local, and reject partial/corrupt JSON.
    with path.open("rb") as stream:
        payload = stream.read(8 * 1024 * 1024 + 1)
    if len(payload) > 8 * 1024 * 1024:
        raise ValueError("Snapshot exceeds 8 MiB")
    state = json.loads(payload)
    if not isinstance(state, dict) or state.get("schema_version") != 1:
        raise ValueError("Unsupported snapshot schema")
    for field in ("npcs", "villages", "events", "echoes"):
        if not isinstance(state.get(field), list):
            raise ValueError(f"Missing collection: {field}")
    return payload


def handler_for(data_path):
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            # Reject foreign Host headers (including DNS rebinding); no CORS.
            allowed = {f"127.0.0.1:{self.server.server_port}", f"localhost:{self.server.server_port}"}
            if self.headers.get("Host") not in allowed:
                self.reply(403, b'{"error":"Localhost only"}', "application/json")
                return
            route = self.path.split("?", 1)[0]
            if route == "/api/state":
                try:
                    self.reply(200, read_snapshot(data_path), "application/json")
                except (OSError, ValueError, UnicodeError) as error:
                    message = {"error": "게임의 JSON을 기다리는 중이에요.", "detail": str(error)}
                    self.reply(503, json.dumps(message, ensure_ascii=False).encode("utf-8"), "application/json")
            elif route in ("/", "/dashboard.js", "/dashboard.css"):
                name, mime = {
                    "/": ("index.html", "text/html"),
                    "/dashboard.js": ("dashboard.js", "text/javascript"),
                    "/dashboard.css": ("dashboard.css", "text/css"),
                }[route]
                try:
                    self.reply(200, Path(__file__).with_name(name).read_bytes(), mime)
                except OSError:
                    self.reply(500, b"Dashboard asset unavailable", "text/plain")
            else:
                self.reply(404, b"Not found", "text/plain")

        def reply(self, status, payload, mime):
            self.send_response(status)
            self.send_header("Content-Type", mime + "; charset=utf-8")
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("Content-Security-Policy", "default-src 'self'; object-src 'none'; frame-ancestors 'none'")
            self.end_headers()
            self.wfile.write(payload)

        def log_message(self, *_):
            pass  # Polling must not flood the operator's terminal.

    return Handler


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data", type=Path, required=True, help="Game Logs/monitor-state.json")
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    if not 1024 <= args.port <= 65535:
        parser.error("port must be in 1024..65535")
    try:
        server = ThreadingHTTPServer(("127.0.0.1", args.port), handler_for(args.data.resolve()))
    except OSError as error:
        parser.error(str(error))
    print(f"Monitor: http://127.0.0.1:{args.port} / JSON: {args.data.resolve()}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


if __name__ == "__main__":
    main()
