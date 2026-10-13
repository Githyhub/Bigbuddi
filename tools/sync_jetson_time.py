import serial
import time
import sys
import datetime

PORT = "COM17"
BAUDRATE = 115200

def wait_for_prompt(ser, timeout=10):
    start = time.time()
    buf = ""
    while time.time() - start < timeout:
        if ser.in_waiting:
            chunk = ser.read(ser.in_waiting).decode("utf-8", errors="replace")
            buf += chunk
            sys.stdout.write(chunk)
            sys.stdout.flush()
            if "jetson@" in buf and (buf.rstrip().endswith("$") or buf.rstrip().endswith("#")):
                return buf
            if "login:" in buf:
                return "login"
        time.sleep(0.05)
    return buf

def execute_cmd(ser, cmd, timeout=30):
    print(f"\n>>> Running: {cmd}", flush=True)
    ser.write(f"{cmd}\n".encode("utf-8"))
    start = time.time()
    buf = ""
    while time.time() - start < timeout:
        if ser.in_waiting:
            chunk = ser.read(ser.in_waiting).decode("utf-8", errors="replace")
            buf += chunk
            sys.stdout.write(chunk)
            sys.stdout.flush()
            if "jetson@" in buf and (buf.rstrip().endswith("$") or buf.rstrip().endswith("#")):
                return buf
        time.sleep(0.05)
    return buf

def main():
    ser = serial.Serial(PORT, BAUDRATE, timeout=1)
    ser.write(b"\x03\x03\r\n")
    time.sleep(0.5)
    wait_for_prompt(ser, timeout=4)
    
    # Current UTC time
    now_utc = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M:%S")
    print(f"Setting Jetson time to UTC: {now_utc}")
    execute_cmd(ser, f"echo jetson | sudo -S date -s '{now_utc}'")
    execute_cmd(ser, "date -u")
    ser.close()

if __name__ == "__main__":
    main()
