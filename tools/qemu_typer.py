#!/usr/bin/env python3
"""Прогон команд в Voder OS под QEMU через монитор (sendkey) + serial-лог."""

import os
import socket
import subprocess
import sys
import time

ISO = "/home/bogdan/voder/build/voder.iso"
LOG = "/tmp/opencode/voder-serial.log"
MON = "/tmp/opencode/voder-mon.sock"

KEYMAP = {
    " ": "spc", "/": "slash", "-": "minus", ".": "dot", "_": "shift-minus",
    "\n": "ret", ":": "shift-semicolon", "*": "shift-8", "=": "equal",
    "\b": "backspace",
}


def mon_cmd(sock, cmd, wait=0.05):
    sock.sendall((cmd + "\n").encode())
    time.sleep(wait)


def type_text(sock, text, delay=0.03):
    for ch in text:
        if ch in KEYMAP:
            key = KEYMAP[ch]
        elif ch.isalpha() and ch.isupper():
            key = "shift-" + ch.lower()
        else:
            key = ch
        mon_cmd(sock, f"sendkey {key}", delay)


def main():
    commands = sys.argv[1:] or ["help"]
    for path in (LOG, MON):
        if os.path.exists(path):
            os.unlink(path)

    qemu = subprocess.Popen([
        "qemu-system-x86_64",
        "-cdrom", ISO,
        "-m", "256M",
        "-display", "none",
        "-serial", f"file:{LOG}",
        "-monitor", f"unix:{MON},server,nowait",
        "-no-reboot",
    ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    try:
        for _ in range(100):
            if os.path.exists(MON) and os.path.exists(LOG):
                break
            time.sleep(0.1)
        time.sleep(4)

        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        sock.connect(MON)
        sock.recv(4096)

        for cmd in commands:
            type_text(sock, cmd + "\n")
            time.sleep(1.2)

        shot = os.environ.get("SHOT")
        if shot:
            mon_cmd(sock, f"screendump {shot}", 0.5)
            time.sleep(1)

        time.sleep(1)
        sock.close()
    finally:
        qemu.terminate()
        try:
            qemu.wait(timeout=5)
        except subprocess.TimeoutExpired:
            qemu.kill()

    with open(LOG, "rb") as fh:
        data = fh.read().decode("utf-8", "replace")
    print(data[-6000:])


if __name__ == "__main__":
    main()
