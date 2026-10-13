import socket
import select
import threading
import sys

def handle_client(client_socket):
    try:
        request = client_socket.recv(8192)
        if not request:
            client_socket.close()
            return
        
        first_line = request.split(b"\n")[0].decode("utf-8", errors="replace")
        parts = first_line.split()
        if len(parts) < 2:
            client_socket.close()
            return
        
        method = parts[0]
        url = parts[1]

        if method.upper() == "CONNECT":
            # HTTPS Tunneling
            host_port = url.split(":")
            host = host_port[0]
            port = int(host_port[1]) if len(host_port) > 1 else 443
            
            remote_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            remote_socket.connect((host, port))
            client_socket.sendall(b"HTTP/1.1 200 Connection Established\r\n\r\n")

            sockets = [client_socket, remote_socket]
            while True:
                r, _, _ = select.select(sockets, [], [], 60)
                if not r:
                    break
                if client_socket in r:
                    data = client_socket.recv(8192)
                    if not data:
                        break
                    remote_socket.sendall(data)
                if remote_socket in r:
                    data = remote_socket.recv(8192)
                    if not data:
                        break
                    client_socket.sendall(data)
            remote_socket.close()
        else:
            # Regular HTTP
            if url.startswith("http://"):
                url = url[7:]
            host_port = url.split("/")[0].split(":")
            host = host_port[0]
            port = int(host_port[1]) if len(host_port) > 1 else 80
            
            remote_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            remote_socket.connect((host, port))
            remote_socket.sendall(request)

            sockets = [client_socket, remote_socket]
            while True:
                r, _, _ = select.select(sockets, [], [], 60)
                if not r:
                    break
                if client_socket in r:
                    data = client_socket.recv(8192)
                    if not data:
                        break
                    remote_socket.sendall(data)
                if remote_socket in r:
                    data = remote_socket.recv(8192)
                    if not data:
                        break
                    client_socket.sendall(data)
            remote_socket.close()
    except Exception as e:
        pass
    finally:
        try:
            client_socket.close()
        except:
            pass

def main():
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("0.0.0.0", 8888))
    server.listen(50)
    print("Proxy server running on port 8888...", flush=True)

    while True:
        client, addr = server.accept()
        t = threading.Thread(target=handle_client, args=(client,), daemon=True)
        t.start()

if __name__ == "__main__":
    main()
