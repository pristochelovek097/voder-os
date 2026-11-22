#!/bin/bash

set -e

# Check if ISO exists
if [ ! -f build/voder.iso ]; then
    echo "ISO not found. Building..."
    ./build.sh
fi

echo "Starting Voder OS in QEMU..."
echo "Press Ctrl+A then X to exit QEMU"
echo ""

# Run QEMU
qemu-system-x86_64 \
    -cdrom build/voder.iso \
    -m 256M \
    -serial stdio \
    -no-reboot \
    -no-shutdown
