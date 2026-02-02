#!/bin/bash
set -e

CERT_DIR="certs"
mkdir -p "$CERT_DIR"

echo "Generating self-signed server certificate..."

# Generate 2048-bit RSA private key
openssl genrsa -out "$CERT_DIR/server.key" 2048

# Generate self-signed certificate valid for 365 days
openssl req -new -x509 \
    -key "$CERT_DIR/server.key" \
    -out "$CERT_DIR/server.crt" \
    -days 365 \
    -subj "/CN=localhost/O=OSR Game Server/C=US"

echo "Certificate generated:"
echo "  Key:  $CERT_DIR/server.key"
echo "  Cert: $CERT_DIR/server.crt"
echo ""
echo "To verify: openssl x509 -in $CERT_DIR/server.crt -text -noout"
