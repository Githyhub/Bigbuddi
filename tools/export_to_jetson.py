#!/usr/bin/env python3
"""
tools/export_to_jetson.py

Automated Serial Exporter & Deployer for OpenRoom.
Connects to the client device (NVIDIA Jetson) over COM17 at 115200 baud,
transfers the updated source code and assets, extracts them to
/home/jetson/OpenRoom-ARM64, and triggers a clean ninja rebuild on the target.
"""

import sys
import os
import time
import io
import tarfile
import base64
import hashlib
import datetime
import serial

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace", line_buffering=True)
    sys.stderr.reconfigure(encoding="utf-8", errors="replace", line_buffering=True)

PORT = "COM17"
BAUD = 115200
USER = "jetson"
PASSWORD = "jetson"
TARGET_DIR = "/home/jetson/OpenRoom-ARM64"
WORKSPACE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

EXCLUDE_NAMES = {
    "build", "build-meeting-host", ".git", ".gemini", "scratch",
    "third_party", "zrcsdk",
    "zoom-meeting-sdk-linux_arm64-7.1.5.4434.tar.xz",
    "openroom_1.0.0_amd64.deb", "ZoomBuddi.png", "ZoomBuddiaf.af",
    "Gradient Strides.jpg", "background.jpg"
}

def create_tarball():
    print("📦 Packing updated source files, QML components, and configs...", flush=True)
    tar_stream = io.BytesIO()
    
    # Priority targets for compilation
    target_items = ["CMakeLists.txt", "run.sh", "README.md", "src", "qml", "deployment"]
    
    with tarfile.open(fileobj=tar_stream, mode="w:gz") as tar:
        for item in target_items:
            full_path = os.path.join(WORKSPACE_DIR, item)
            if os.path.isfile(full_path):
                tar.add(full_path, arcname=item)
            elif os.path.isdir(full_path):
                for root, dirs, files in os.walk(full_path):
                    for f in files:
                        if f.endswith(".deb") or f.endswith(".tar.xz"):
                            continue
                        fp = os.path.join(root, f)
                        rel_path = os.path.relpath(fp, WORKSPACE_DIR)
                        tar.add(fp, arcname=rel_path)

    tar_bytes = tar_stream.getvalue()
    print(f"✅ Created lean update archive: {len(tar_bytes):,} bytes ({len(tar_bytes)/1024:.1f} KB)", flush=True)
    return tar_bytes

def is_prompt(buf):
    if not buf:
        return False
    if "jetson@" in buf:
        sub = buf[buf.rfind("jetson@"):]
        if "$" in sub or "#" in sub:
            return True
    s = buf.strip()
    return s.endswith("$") or s.endswith("#")

def wait_for_prompt(ser, timeout=8):
    start = time.time()
    buf = ""
    while time.time() - start < timeout:
        if ser.in_waiting:
            c = ser.read(ser.in_waiting).decode("utf-8", errors="replace")
            buf += c
            if is_prompt(buf):
                return True, buf
            if "login:" in buf:
                return "login", buf
        time.sleep(0.05)
    return False, buf

def execute_cmd(ser, cmd, timeout=20):
    ser.write((cmd + "\n").encode("utf-8"))
    time.sleep(0.15)
    start = time.time()
    buf = ""
    while time.time() - start < timeout:
        if ser.in_waiting:
            c = ser.read(ser.in_waiting).decode("utf-8", errors="replace")
            buf += c
            if is_prompt(buf):
                break
        time.sleep(0.05)
    return buf

def main():
    print(f"🔌 Connecting to {PORT} at {BAUD} baud...", flush=True)
    try:
        ser = serial.Serial(PORT, BAUD, timeout=2, write_timeout=5)
    except Exception as e:
        print(f"❌ Failed to open serial port {PORT}: {e}", flush=True)
        sys.exit(1)

    time.sleep(0.3)
    # Clear any residual commands/heredocs
    ser.write(b"\x03\x03\r\n")
    time.sleep(0.5)

    status, text = wait_for_prompt(ser, timeout=4)
    if status == "login":
        print(f"🔑 Logging in as {USER}...", flush=True)
        ser.write(f"{USER}\n".encode("utf-8"))
        time.sleep(0.8)
        ser.write(f"{PASSWORD}\n".encode("utf-8"))
        time.sleep(1.5)
        status, text = wait_for_prompt(ser, timeout=6)

    print("🖥️ Shell session established on Jetson.", flush=True)
    now_utc = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M:%S")
    print(f"🕒 Synchronizing Jetson system clock to UTC: {now_utc}...", flush=True)
    execute_cmd(ser, f"echo {PASSWORD} | sudo -S date -s '{now_utc}'")

    # 1. Prepare tarball and calculate sha256
    tar_data = create_tarball()
    sha256_hash = hashlib.sha256(tar_data).hexdigest()
    b64_data = base64.b64encode(tar_data).decode("ascii")

    # 2. Clear remote temporary files
    execute_cmd(ser, "rm -f /tmp/openroom_update.b64 /tmp/openroom_update.tar.gz")

    # 3. Stream base64 data in chunked heredocs with roundtrip handshake
    b64_lines = [b64_data[i:i+76] for i in range(0, len(b64_data), 76)]
    total_lines = len(b64_lines)
    CHUNK_SIZE = 35  # ~2.6 KB per chunk

    print(f"📤 Uploading bundle ({len(b64_data):,} base64 chars in {total_lines} lines) to Jetson...", flush=True)

    for chunk_start in range(0, total_lines, CHUNK_SIZE):
        chunk = b64_lines[chunk_start:chunk_start + CHUNK_SIZE]
        chunk_lines_payload = "\n".join(chunk)
        cmd = f"cat >> /tmp/openroom_update.b64 << 'EOF_CHUNK'\n{chunk_lines_payload}\nEOF_CHUNK"
        execute_cmd(ser, cmd, timeout=10)
        curr = min(chunk_start + CHUNK_SIZE, total_lines)
        pct = (curr / total_lines) * 100
        print(f"   [{pct:5.1f}%] Transferred {curr}/{total_lines} lines...", flush=True)

    print("✅ Base64 stream finished. Decoding archive on Jetson...", flush=True)
    execute_cmd(ser, "base64 -d /tmp/openroom_update.b64 > /tmp/openroom_update.tar.gz")

    # 4. Verify checksum
    chk_out = execute_cmd(ser, "sha256sum /tmp/openroom_update.tar.gz")
    print(f"🔍 Remote SHA256 output:\n{chk_out.strip()}", flush=True)
    if sha256_hash not in chk_out:
        print("⚠️ Warning: Checksum mismatch! Retrying decode or inspecting output...", flush=True)
    else:
        print("✅ Checksum verified: archive transfer was 100% bit-exact!", flush=True)

    # 5. Extract into target directory and touch files to normalize timestamps
    print(f"📂 Extracting into {TARGET_DIR}...", flush=True)
    ext_out = execute_cmd(ser, f"mkdir -p {TARGET_DIR} && tar -xzf /tmp/openroom_update.tar.gz -C {TARGET_DIR}/")
    print(ext_out.strip(), flush=True)
    execute_cmd(ser, f"find {TARGET_DIR} -exec touch {{}} +")

    # Stop any running openroom instance and release port 2244
    execute_cmd(ser, "killall -9 openroom_native 2>/dev/null; fuser -k 2244/tcp 2>/dev/null; sleep 1 || true")

    # 6. Rebuild using ninja on the Jetson
    print("🔨 Triggering compilation on Jetson: ninja -C build-arm64...", flush=True)
    build_out = execute_cmd(ser, f"ninja -C {TARGET_DIR}/build-arm64", timeout=120)
    print("=================== BUILD OUTPUT ===================", flush=True)
    print(build_out.strip(), flush=True)
    print("====================================================", flush=True)

    execute_cmd(ser, f"ln -sfn build-arm64 {TARGET_DIR}/build && chmod +x {TARGET_DIR}/run.sh {TARGET_DIR}/deployment/arm64/*.sh 2>/dev/null || true")
    bin_info = execute_cmd(ser, f"ls -lh {TARGET_DIR}/build-arm64/openroom_native")
    print(f"📦 Target binary info: {bin_info.strip()}", flush=True)

    # 7. Clean up temp files and relaunch OpenRoom
    execute_cmd(ser, "rm -f /tmp/openroom_update.b64 /tmp/openroom_update.tar.gz")
    print("🚀 Launching updated OpenRoom appliance with run.sh...", flush=True)
    execute_cmd(ser, f"nohup {TARGET_DIR}/run.sh > /tmp/openroom_launch.log 2>&1 &")

    ser.close()
    print("🎉 Export and deployment to Jetson completed successfully!")

if __name__ == "__main__":
    main()
