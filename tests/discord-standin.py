#!/usr/bin/env python3
"""A stand-in for the Discord client, for testing the Discord status.

    tests/discord-standin.py DIR LOG SECONDS

Listens on DIR/discord-ipc-0 for SECONDS and writes every frame it gets to
LOG, one line each with the time. It answers the handshake and every
command the way Discord does, so runtime/discord.c sees a working Discord.
Start ReSettlered II with S2R_DISCORD_DIR=DIR to talk to it instead of the
real one.

On Windows, where Discord listens on named pipes and Python has no Unix
sockets, DIR is a prefix for the pipe name instead, such as
\\\\.\\pipe\\s2r-test-, and the stand-in listens on DIRdiscord-ipc-0.
"""
import json, os, struct, sys, threading, time
d, log, secs = sys.argv[1], open(sys.argv[2], 'w', encoding='utf-8'), float(sys.argv[3])
t0 = time.time()


def say(text):
    print(f'{time.time()-t0:6.1f} {text}', file=log, flush=True)


if sys.platform == 'win32':
    from multiprocessing.connection import Listener

    # A message-mode pipe: the runtime writes each frame in one piece, so a
    # message is a frame, and it reads the answers as plain bytes.
    class Conn:
        def __init__(self, c):
            self.c = c

        def frame(self):
            """(op, body) of the next frame, None after a second without"""
            if not self.c.poll(1):
                return None
            try:
                b = self.c.recv_bytes()
            except (EOFError, OSError):
                raise EOFError
            op, n = struct.unpack('<II', b[:8])
            return op, json.loads(b[8:8 + n])

        def send(self, b):
            self.c.send_bytes(b)

    srv = Listener(d + 'discord-ipc-0', family='AF_PIPE')
    waiting = []

    def accept_loop():
        # accept() has no timeout on pipes, so it runs beside the main loop
        while True:
            waiting.append(srv.accept())
    threading.Thread(target=accept_loop, daemon=True).start()

    def accept():
        while not waiting:
            time.sleep(0.1)
            if time.time() - t0 >= secs:
                return None
        return Conn(waiting.pop(0))
else:
    import socket

    class Conn:
        def __init__(self, c):
            self.c = c
            c.settimeout(1)

        def recv(self, n):
            b = b''
            while len(b) < n:
                x = self.c.recv(n - len(b))
                if not x:
                    raise EOFError
                b += x
            return b

        def frame(self):
            try:
                op, n = struct.unpack('<II', self.recv(8))
            except socket.timeout:
                return None
            return op, json.loads(self.recv(n))

        def send(self, b):
            self.c.sendall(b)

    path = os.path.join(d, 'discord-ipc-0')
    if os.path.exists(path):
        os.unlink(path)
    srv = socket.socket(socket.AF_UNIX)
    srv.bind(path)
    srv.listen(4)
    srv.settimeout(1)

    def accept():
        try:
            return Conn(srv.accept()[0])
        except socket.timeout:
            return None


def answer(c, op, obj):
    b = json.dumps(obj).encode()
    c.send(struct.pack('<II', op, len(b)) + b)


while time.time() - t0 < secs:
    c = accept()
    if not c:
        continue
    say('connect')
    try:
        while time.time() - t0 < secs:
            f = c.frame()
            if not f:
                continue
            op, body = f
            say(f'op{op} {json.dumps(body, ensure_ascii=False)}')
            if op == 0:
                answer(c, 1, {'cmd': 'DISPATCH', 'evt': 'READY', 'data': {'v': 1}})
            elif op == 1:
                answer(c, 1, {'cmd': body.get('cmd'), 'evt': None, 'nonce': body.get('nonce'), 'data': {}})
    except EOFError:
        say('closed')
os._exit(0)
