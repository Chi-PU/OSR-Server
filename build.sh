#!/bin/bash
echo "Building OSR Game Server..."
mkdir -p build
cd build
cmake ..
make -j$(nproc)
cd ..
echo "✓ Build complete! Run: ./build/osr_server"
