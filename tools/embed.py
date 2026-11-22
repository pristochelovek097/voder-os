#!/usr/bin/env python3
"""Генерирует C-заголовок с ELF-бинарниками для встраивания в ramfs.

Использование:
    tools/embed.py userspace_bash_elf=userspace/bash.elf ... > kernel/init_elf.h
"""

import sys


def emit(path, symbol, out):
    with open(path, "rb") as fh:
        data = fh.read()

    out.write(f"/* Сгенерировано tools/embed.py из {path} — не редактировать вручную. */\n")
    out.write(f"unsigned char {symbol}[] = {{\n")
    for i in range(0, len(data), 12):
        chunk = data[i:i + 12]
        out.write("    " + ", ".join(f"0x{b:02x}" for b in chunk) + ",\n")
    out.write("};\n")
    out.write(f"unsigned int {symbol}_len = {len(data)};\n\n")


def main(argv):
    if len(argv) < 2:
        print(__doc__, file=sys.stderr)
        return 1

    out = sys.stdout
    out.write("/* ELF-образы userspace, встроенные в ядро. */\n\n")
    for item in argv[1:]:
        if "=" not in item:
            print(f"неверный аргумент: {item}", file=sys.stderr)
            return 1
        symbol, path = item.split("=", 1)
        emit(path, symbol, out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
