#!/bin/bash
if [ ! -f "build/osr_server" ]; then
    echo "Building first..."
    ./build.sh
fi
echo "Starting server..."
./build/osr_server
