#!/bin/bash
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

# Check for certs
if [ ! -f "$PROJECT_DIR/certs/jwt_private.pem" ]; then
    echo "JWT keys not found. Run ./generate_jwt_keys.sh first."
    exit 1
fi

if [ ! -f "$PROJECT_DIR/certs/server.crt" ]; then
    echo "TLS certs not found. Run ./generate_certs.sh first."
    exit 1
fi

# Install dependencies if needed
if [ ! -d "$SCRIPT_DIR/venv" ]; then
    echo "Creating virtual environment..."
    python3 -m venv "$SCRIPT_DIR/venv"
    "$SCRIPT_DIR/venv/bin/pip" install -r "$SCRIPT_DIR/requirements.txt"
fi

echo "Starting OSR Auth Server on https://0.0.0.0:8443"
cd "$SCRIPT_DIR"
"$SCRIPT_DIR/venv/bin/python" app.py
