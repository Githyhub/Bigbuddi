"""Exercise the real Zoom library against a local TLS/WebSocket gateway.

Only generated credentials and synthetic images are used. This is not a live Zoom test.
"""
import base64
import hashlib
import json
import pathlib
import socket
import socketserver
import ssl
import struct
import subprocess
import sys
import tempfile
import threading
import time


def exact(connection, size):
    chunks = bytearray()
    while len(chunks) < size:
        chunk = connection.recv(size - len(chunks))
        if not chunk:
            raise EOFError()
        chunks.extend(chunk)
    return bytes(chunks)


def receive(connection):
    first, second = exact(connection, 2)
    size = second & 127
    if size == 126:
        size = struct.unpack("!H", exact(connection, 2))[0]
    elif size == 127:
        size = struct.unpack("!Q", exact(connection, 8))[0]
    if size > 65536:
        raise ValueError("oversized client message")
    mask = exact(connection, 4) if second & 128 else None
    body = exact(connection, size)
    if mask:
        body = bytes(value ^ mask[index % 4] for index, value in enumerate(body))
    if first & 15 == 8:
        raise EOFError()
    return json.loads(body)


def send(connection, message):
    payload = json.dumps(message).encode()
    header = bytes([0x81, len(payload)]) if len(payload) < 126 else bytes([0x81, 126]) + struct.pack("!H", len(payload))
    connection.sendall(header + payload)


def run(binary, codec):
    with tempfile.TemporaryDirectory(prefix="openroom-rtms-") as folder:
        folder = pathlib.Path(folder)
        cert, key = folder / "cert.pem", folder / "key.pem"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
                        "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost",
                        "-keyout", str(key), "-out", str(cert)], check=True, capture_output=True)
        image = folder / ("frame.jpg" if codec == "jpeg" else "frame.h264")
        encoder_options = ["-frames:v", "1", "-threads", "1"] if codec == "jpeg" else [
            "-frames:v", "4", "-c:v", "libx264", "-threads", "1", "-preset", "ultrafast", "-tune", "zerolatency"]
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=c=red:s=64x48:r=25",
                        *encoder_options, str(image)], check=True)
        encoded = base64.b64encode(image.read_bytes()).decode()
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(cert, key)
        errors = []
        saw_video_config = threading.Event()

        class Handler(socketserver.BaseRequestHandler):
            def handle(self):
                try:
                    with context.wrap_socket(self.request, server_side=True) as connection:
                        connection.settimeout(15)
                        header = bytearray()
                        while not header.endswith(b"\r\n\r\n"):
                            header.extend(exact(connection, 1))
                            if len(header) > 16384:
                                raise ValueError("oversized upgrade header")
                        headers = dict(line.split(":", 1) for line in header.decode().split("\r\n")[1:] if ":" in line)
                        websocket_key = next(value.strip() for name, value in headers.items() if name.lower() == "sec-websocket-key")
                        accept = base64.b64encode(hashlib.sha1((websocket_key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").encode()).digest()).decode()
                        connection.sendall(("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + accept + "\r\n\r\n").encode())
                        request = receive(connection)
                        if request["msg_type"] == 1:
                            send(connection, {"msg_type": 2, "protocol_version": 1, "sequence": 0, "status_code": 0,
                                "media_server": {"server_urls": {"video": endpoint, "all": endpoint}}})
                            while True:
                                receive(connection)
                        elif request["msg_type"] == 3:
                            video = request["media_params"]["video"]
                            assert video["codec"] == (5 if codec == "jpeg" else 7)
                            assert video["fps"] == (5 if codec == "jpeg" else 25)
                            assert request["media_type"] == 2
                            saw_video_config.set()
                            send(connection, {"msg_type": 4, "protocol_version": 1, "sequence": 0,
                                "status_code": 0, "payload_encrypted": False, "media_params": {"video": video}})
                            for index in range(25):
                                send(connection, {"msg_type": 15, "content": {"user_id": 1234,
                                    "user_name": "Synthetic speaker", "timestamp": int(time.time() * 1000),
                                    "data": encoded}})
                                time.sleep(0.2)
                        else:
                            raise ValueError("unexpected handshake")
                except (EOFError, BrokenPipeError, ConnectionResetError, ssl.SSLEOFError):
                    pass
                except Exception as exc:
                    errors.append(str(exc))

        class Server(socketserver.ThreadingTCPServer):
            allow_reuse_address = True
            daemon_threads = True

        with Server(("127.0.0.1", 0), Handler) as server:
            endpoint = f"wss://localhost:{server.server_address[1]}/media"
            session = folder / "session.json"
            session.write_text(json.dumps({"meeting_uuid": "synthetic-meeting", "rtms_stream_id": "synthetic-stream",
                "signature": "a" * 64, "server_urls": endpoint, "ca_file": str(cert), "codec": codec}))
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                result = subprocess.run([binary, str(session)], timeout=25)
                if result.returncode or errors or not saw_video_config.is_set():
                    print("Loopback gateway errors:", errors, file=sys.stderr)
                    return 1
            finally:
                server.shutdown()
        return 0


if __name__ == "__main__":
    sys.exit(run(sys.argv[1], sys.argv[2]))
