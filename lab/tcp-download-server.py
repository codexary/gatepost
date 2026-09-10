#!/usr/bin/env python3
"""Serve one full ticket download with a selected Linux TCP congestion control."""
import os
import socket
import sys

algorithm, port_text = sys.argv[1:]
file_path = '/src/lab/data/tickets.gpb'
with socket.socket() as listener:
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(('0.0.0.0', int(port_text)))
    listener.listen(1)
    print(f'listening=0.0.0.0:{port_text} algorithm={algorithm}', flush=True)
    with listener.accept()[0] as client:
        client.setsockopt(socket.IPPROTO_TCP, socket.TCP_CONGESTION, algorithm.encode())
        request = b''
        while b'\r\n\r\n' not in request:
            chunk = client.recv(4096)
            if not chunk:
                raise RuntimeError('client closed before request')
            request += chunk
        size = os.path.getsize(file_path)
        client.sendall(f'HTTP/1.1 200 OK\r\nContent-Length: {size}\r\n'
                       'Connection: close\r\n\r\n'.encode())
        with open(file_path, 'rb') as source:
            while chunk := source.read(65536):
                client.sendall(chunk)
        print(f'completed_bytes={size} algorithm={algorithm}', flush=True)
