"""Makes test packets with the Opus library inside Edge: OUT/NAME.pkt (length-prefixed packets) and OUT/NAME.pcm (its own decoding, 16-bit stereo).
make.py OUT makes the packets too; make.py OUT PACKETS... decodes the ones in those files."""
import base64
import http.server
import json
import os
import struct
import subprocess
import sys
import tempfile
import threading

EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
out = sys.argv[1]
page = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make.html"), "rb").read()
done = threading.Event()


def packets_of(path):
    data, at, out = open(path, "rb").read(), 0, []
    while at < len(data):
        (n,) = struct.unpack_from("<I", data, at)
        out.append(base64.b64encode(data[at + 4:at + 4 + n]).decode())
        at += 4 + n
    return out


jobs = json.dumps([{"name": os.path.splitext(os.path.basename(p))[0], "packets": packets_of(p)} for p in sys.argv[2:]]).encode()


class Page(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.end_headers()
        self.wfile.write(jobs if self.path == "/jobs" else page)

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.send_response(200)
        self.end_headers()
        os.makedirs(out, exist_ok=True)
        for item in body:
            if "error" in item:
                print(item["name"], "failed:", item["error"])
                continue
            if "source" in item:
                with open(os.path.join(out, item["name"] + ".f32"), "wb") as f:
                    f.write(base64.b64decode(item["source"]))
                continue
            packets = [base64.b64decode(p) for p in item["packets"]]
            with open(os.path.join(out, item["name"] + ".pkt"), "wb") as f:
                f.write(b"".join(struct.pack("<I", len(p)) + p for p in packets))
            with open(os.path.join(out, item["name"] + ".pcm"), "wb") as f:
                f.write(base64.b64decode(item["pcm"]))
            print(item["name"], len(packets), "packets, kinds", sorted({p[0] >> 3 for p in packets}), "stereo", sorted({p[0] >> 2 & 1 for p in packets}), "bytes", sum(map(len, packets)))
        done.set()


server = http.server.HTTPServer(("127.0.0.1", 0), Page)
threading.Thread(target=server.serve_forever, daemon=True).start()
with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
    edge = subprocess.Popen([EDGE, "--headless=new", "--no-first-run", f"--user-data-dir={profile}", f"http://127.0.0.1:{server.server_port}/"], stderr=subprocess.DEVNULL)
    ok = done.wait(50)
    edge.terminate()
    edge.wait(10)
sys.exit(0 if ok else "Edge gave no answer")
