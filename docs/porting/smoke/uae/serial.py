#!/usr/bin/env python3
"""Drive a RetroBSD shell on WinUAE's TCP serial port (boot-a3000, D78).

Usage: serial.py port transcript cmds [gdbport]

WinUAE listens on 127.0.0.1:port (unix.serial_port=TCP://127.0.0.1:port/wait)
and waits for this connection before it starts the machine.  Everything the
kernel sends goes to the transcript file.  At the login prompt this logs in
as root, then runs the lines of cmds one at a time, in the format of the
QEMU console tests (run_console in run.sh):

    command             run, then wait for the shell to finish it
    @send text          type text without waiting
    @wait pattern       wait for a line matching the regular expression
    @elapsed lo hi      the previous command took lo to hi seconds of host time
    @keys [text]        type text and Return on the Amiga keyboard (D92)

@keys plays US keyboard raw codes through WinUAE's GDB stub on gdbport
(debugging_features=gdbserver): it speaks the GDB remote protocol itself,
queues a "monitor input sequence", lets the machine run until the stub
reports the sequence completed, and detaches.

and ends with "sync; halt".  The exit status is 0 if every step was seen in
time, else 1 with the reason on stderr.
"""
import re
import socket
import sys
import time

port, transcript, cmds = int(sys.argv[1]), sys.argv[2], sys.argv[3]
gdbport = int(sys.argv[4]) if len(sys.argv) > 4 else 0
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


# Amiga raw key codes of the US keymap (Hardware Reference Manual,
# appendix H, and sys/m68k/cons/kmap_us.c): unshifted, shifted.
KEYROWS = [
    (0x00, "`1234567890-=\\", "~!@#$%^&*()_+|"),
    (0x10, "qwertyuiop[]", "QWERTYUIOP{}"),
    (0x20, "asdfghjkl;'", 'ASDFGHJKL:"'),
    (0x31, "zxcvbnm,./", "ZXCVBNM<>?"),
]
KEYS = {" ": (0x40, False), "\r": (0x44, False), "\t": (0x42, False)}
for base, plain, shifted in KEYROWS:
    for i, c in enumerate(plain):
        KEYS[c] = (base + i, False)
    for i, c in enumerate(shifted):
        KEYS[c] = (base + i, True)
LSHIFT = 0x60
FRAMES = 5      # frames between key events, for the keyboard handshake


def gdb_packet(g, data):
    """Send one remote protocol packet and return its reply."""
    g.sendall(b"$%s#%02x" % (data, sum(data) & 255))
    rx = b""
    while True:
        rx += g.recv(4096)
        m = re.search(rb"\$([^#]*)#..", rx)
        if m:
            g.sendall(b"+")
            return m.group(1)


def gdb_monitor(g, command):
    reply = gdb_packet(g, b"qRcmd," + command.encode().hex().encode())
    if reply.startswith(b"E") or reply == b"":
        fail("WinUAE monitor '%s' failed: %r" % (command.split(";")[0], reply))
    return bytes.fromhex(reply.decode()).decode() if reply != b"OK" else ""


def type_keys(text):
    if not gdbport:
        fail("@keys without a GDB port")
    steps = []
    for c in text + "\r":
        if c not in KEYS:
            fail("@keys: no key for %r" % c)
        code, shift = KEYS[c]
        events = [(code, 1), (code, 0)]
        if shift:
            events = [(LSHIFT, 1)] + events + [(LSHIFT, 0)]
        steps += ["%x 0 0 %x %x" % (FRAMES, k, v) for k, v in events]
    if len(steps) > 256:
        fail("@keys: more than 256 key events")
    g = socket.create_connection(("127.0.0.1", gdbport), timeout=30)
    # Connecting stops the machine; "?" waits for that stop.
    gdb_packet(g, b"?")
    gdb_monitor(g, "input sequence " + ";".join(steps))
    g.sendall(b"$c#63")
    end = time.time() + 60
    while '"state":"completed"' not in gdb_monitor(g, "input status"):
        if time.time() > end:
            fail("@keys: WinUAE did not play the keys")
        time.sleep(0.5)
    gdb_packet(g, b"D")
    g.close()


if not wait_for(r"login: $", 120):
    fail("no login prompt")
send("root")
if wait_for(r"^Password:", 10):
    send("")
if not wait_for(r"^Welcome to RetroBSD", 20):
    fail("no login")
# Type only at the prompt: typed ahead, a command's output follows the
# prompt the shell prints after its echo, on the same line.
if not wait_for(r"^# $", 20):
    fail("no prompt after the login")
n = 0
took = 0.0
for line in open(cmds):
    line = line.rstrip("\n")
    if not line or line.startswith("#"):
        continue
    if line.startswith("@send "):
        send(line[6:])
    elif line == "@keys" or line.startswith("@keys "):
        type_keys(line[6:])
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
        if not wait_for(r"^# $", 10):
            fail("no prompt after: " + line)
send("sync; halt")
if not wait_for(r"halted", 30):
    fail("no halt")
