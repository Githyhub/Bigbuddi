import serial
import time
import sys

PORT = "COM17"
BAUDRATE = 115200
USER = "jetson"
PASSWORD = "jetson"

def wait_for_prompt(ser, timeout=10):
    start = time.time()
    buf = ""
    while time.time() - start < timeout:
        if ser.in_waiting:
            chunk = ser.read(ser.in_waiting).decode("utf-8", errors="replace")
            buf += chunk
            if "jetson@" in buf and (buf.rstrip().endswith("$") or buf.rstrip().endswith("#")):
                return "prompt", buf
            if "login:" in buf:
                return "login", buf
        time.sleep(0.05)
    return False, buf

def execute_cmd(ser, cmd, timeout=30):
    print(f"\n>>> Running: {cmd}", flush=True)
    ser.write(f"{cmd}\n".encode("utf-8"))
    start = time.time()
    buf = ""
    while time.time() - start < timeout:
        if ser.in_waiting:
            chunk = ser.read(ser.in_waiting).decode("utf-8", errors="replace")
            buf += chunk
            if "jetson@" in buf and (buf.rstrip().endswith("$") or buf.rstrip().endswith("#")):
                break
        time.sleep(0.05)
    print(buf.encode('ascii', errors='replace').decode('ascii'), flush=True)
    return buf

def main():
    ser = serial.Serial(PORT, BAUDRATE, timeout=1)
    ser.write(b"\x03\x03\r\n")
    time.sleep(0.5)
    status, _ = wait_for_prompt(ser, timeout=4)
    if status == "login":
        ser.write(f"{USER}\n".encode("utf-8"))
        time.sleep(0.8)
        ser.write(f"{PASSWORD}\n".encode("utf-8"))
        time.sleep(1.5)
        wait_for_prompt(ser, timeout=6)
    
    execute_cmd(ser, "tail -n 60 /home/jetson/.local/state/openroom/openroom.log")
    ser.close()

if __name__ == "__main__":
    main()
