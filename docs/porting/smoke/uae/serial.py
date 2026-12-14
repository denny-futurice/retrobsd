#!/usr/bin/env python3
"""Drive a RetroBSD shell on WinUAE's TCP serial port (boot-a3000, D78).

Usage: serial.py port transcript cmds

WinUAE listens on 127.0.0.1:port (unix.serial_port=TCP://127.0.0.1:port/wait)
and waits for this connection before it starts the machine.  Everything the
kernel sends goes to the transcript file.  At the login prompt this logs in
as root, then runs the lines of cmds one at a time, in the format of the
QEMU console tests (run_console in run.sh):

    command             run, then wait for the shell to finish it
    @send text          type text without waiting
    @wait pattern       wait for a line matching the regular expression
    @elapsed lo hi      the previous command took lo to hi seconds of host time

and ends with "sync; halt".  The exit status is 0 if every step was seen in
time, else 1 with the reason on stderr.
"""
import re
import socket
import sys
import time

port, transcript, cmds = int(sys.argv[1]), sys.argv[2], sys.argv[3]
out = open(transcript, "wb")
buf = b""


def connect():
    end = time.time() + 30
    while True:
        try:
            return socket.create_connection(("127.0.0.1", port), timeout=1)
        except OSError:
            if time.time() > end:
                raise
            time.sleep(0.5)


def fail(msg):
    sys.stderr.write("%s\n" % msg)
    sys.exit(1)


sock = connect()
sock.settimeout(0.2)


def wait_for(pattern, seconds):
    """Wait for a line matching pattern; consume the text up to it."""
    global buf
    rx = re.compile(pattern.encode(), re.M)
    end = time.time() + seconds
    while True:
        m = rx.search(buf.replace(b"\r", b""))
        if m:
            text = buf.replace(b"\r", b"")
            buf = text[m.end():]
            return True
        if time.time() > end:
            return False
        try:
            data = sock.recv(4096)
        except socket.timeout:
            continue
        if not data:
            return False
        out.write(data)
        out.flush()
        buf += data


def send(text):
    # Paula has no FIFO: type slowly so that the receive interrupt keeps up.
    for c in (text + "\r").encode():
        sock.sendall(bytes([c]))
        time.sleep(0.005)


if not wait_for(r"login: $", 120):
    fail("no login prompt")
send("root")
if wait_for(r"^Password:", 10):
    send("")
if not wait_for(r"^Welcome to RetroBSD", 20):
    fail("no login")
n = 0
took = 0.0
for line in open(cmds):
    line = line.rstrip("\n")
    if not line or line.startswith("#"):
        continue
    if line.startswith("@send "):
        send(line[6:])
    elif line.startswith("@wait "):
        if not wait_for(line[6:], 60):
            fail("no line matching: " + line[6:])
    elif line.startswith("@elapsed "):
        lo, hi = map(float, line.split()[1:3])
        if not lo <= took <= hi:
            fail("took %.1f s, not %g to %g s" % (took, lo, hi))
    else:
        n += 1
        start = time.time()
        send("%s; echo @@%d@" % (line, n))
        if not wait_for(r"^@@%d@" % n, 60):
            fail("no prompt after: " + line)
        took = time.time() - start
send("sync; halt")
if not wait_for(r"halted", 30):
    fail("no halt")
