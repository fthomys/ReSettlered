#!/usr/bin/env python3
"""A stand-in for the Discord client, for testing the Discord status.

    tests/discord-standin.py DIR LOG SECONDS

Listens on DIR/discord-ipc-0 for SECONDS and writes every frame it gets to
LOG, one line each with the time. It answers the handshake and every
command the way Discord does, so runtime/discord.c sees a working Discord.
Start ReSettlered with S2R_DISCORD_DIR=DIR to talk to it instead of the
real one.
"""
import json, os, socket, struct, sys, time
d, log, secs = sys.argv[1], open(sys.argv[2], 'w'), float(sys.argv[3])
path = os.path.join(d, 'discord-ipc-0')
if os.path.exists(path):
    os.unlink(path)
srv = socket.socket(socket.AF_UNIX); srv.bind(path); srv.listen(4); srv.settimeout(1)
t0 = time.time()
def frame(c, op, obj):
    b = json.dumps(obj).encode(); c.sendall(struct.pack('<II', op, len(b)) + b)
def recv(c, n):
    b = b''
    while len(b) < n:
        x = c.recv(n - len(b))
        if not x: raise EOFError
        b += x
    return b
while time.time() - t0 < secs:
    try:
        c, _ = srv.accept()
    except socket.timeout:
        continue
    c.settimeout(1)
    print(f'{time.time()-t0:6.1f} connect', file=log, flush=True)
    try:
        while time.time() - t0 < secs:
            try:
                op, n = struct.unpack('<II', recv(c, 8))
            except socket.timeout:
                continue
            body = json.loads(recv(c, n))
            print(f'{time.time()-t0:6.1f} op{op} {json.dumps(body, ensure_ascii=False)}', file=log, flush=True)
            if op == 0:
                frame(c, 1, {'cmd': 'DISPATCH', 'evt': 'READY', 'data': {'v': 1}})
            elif op == 1:
                frame(c, 1, {'cmd': body.get('cmd'), 'evt': None, 'nonce': body.get('nonce'), 'data': {}})
    except EOFError:
        print(f'{time.time()-t0:6.1f} closed', file=log, flush=True)
