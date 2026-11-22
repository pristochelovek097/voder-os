import pty
import os
import subprocess
import time

master, slave = pty.openpty()

p = subprocess.Popen(
    ["qemu-system-x86_64", "-cdrom", "build/voder.iso", "-m", "256M", "-serial", "stdio", "-display", "none"],
    stdin=slave,
    stdout=slave,
    stderr=slave,
    close_fds=True
)

os.close(slave)
time.sleep(2)
os.write(master, b'ls\n')
time.sleep(1)
os.write(master, b'help\n')
time.sleep(1)
p.terminate()

out = b''
while True:
    try:
        out += os.read(master, 1024)
    except Exception:
        break
print(out.decode('utf-8', errors='ignore'))
