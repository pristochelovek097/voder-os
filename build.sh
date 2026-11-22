#!/bin/bash

set -e

echo "Building Voder OS..."

# Create build directory
mkdir -p build

# Build kernel
make clean 2>/dev/null || true
make all

# Create ISO
make iso

echo "Build complete!"
echo "ISO image: build/voder.iso"
