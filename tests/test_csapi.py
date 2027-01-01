import socket
import time
import subprocess
import os

print("--- Testing Native C++ ZR-CSAPI Line Protocol on TCP port 2244 ---")
env = os.environ.copy()
env['DISPLAY'] = ':0'
env['LIBGL_ALWAYS_SOFTWARE'] = '1'
env['QT_QUICK_BACKEND'] = 'software'

proc = subprocess.Popen(['./build/openroom_native'], env=env)
time.sleep(1.5)

try:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect(('127.0.0.1', 2244))

    banner = s.recv(1024).decode('utf-8')
    print("BANNER RECEIVED:")
    print(banner.strip())

    s.sendall(b"zStatus Call\r\n")
    time.sleep(0.1)
    res1 = s.recv(1024).decode('utf-8')
    print("zStatus Call ->", res1.strip())
    assert "*s Call Status: Idle" in res1, "Expected Idle status"

    s.sendall(b"zCommand Dial Start: 9876543210 246810\r\n")
    time.sleep(0.2)
    res2 = s.recv(1024).decode('utf-8')
    print("zCommand Dial Start ->", res2.strip())
    assert "*r DialResult: Success" in res2, "Expected DialResult: Success"

    s.sendall(b"zCommand Audio Mute: on\r\n")
    time.sleep(0.1)
    res3 = s.recv(1024).decode('utf-8')
    print("zCommand Audio Mute: on ->", res3.strip())
    assert "*r AudioMute: on" in res3, "Expected AudioMute: on"

    s.sendall(b"zCommand Video Mute: on\r\n")
    time.sleep(0.1)
    res_video = s.recv(1024).decode('utf-8')
    print("zCommand Video Mute: on ->", res_video.strip())
    assert "*r VideoMute: on" in res_video, "Expected VideoMute: on"

    s.sendall(b"zCommand Call Disconnect\r\n")
    time.sleep(0.1)
    res4 = s.recv(1024).decode('utf-8')
    print("zCommand Call Disconnect ->", res4.strip())
    assert "*r CallDisconnect: Success" in res4, "Expected CallDisconnect: Success"

    s.close()
    print("✓ ALL ZR-CSAPI TESTS PASSED 100%!")
finally:
    proc.terminate()
    proc.wait()
