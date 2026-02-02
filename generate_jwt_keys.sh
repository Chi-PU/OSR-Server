#!/bin/bash
set -e

KEY_DIR="certs"
mkdir -p "$KEY_DIR"

echo "Generating RSA-2048 keypair for JWT signing..."

# Generate RSA private key (used by auth server to sign tokens)
openssl genrsa -out "$KEY_DIR/jwt_private.pem" 2048

# Extract public key (used by game server to verify tokens)
openssl rsa -in "$KEY_DIR/jwt_private.pem" -pubout -out "$KEY_DIR/jwt_public.pem"

# Set restrictive permissions on private key
chmod 600 "$KEY_DIR/jwt_private.pem"
chmod 644 "$KEY_DIR/jwt_public.pem"

echo ""
echo "JWT keys generated:"
echo "  Private key (auth server): $KEY_DIR/jwt_private.pem"
echo "  Public key (game server):  $KEY_DIR/jwt_public.pem"
echo ""
echo "IMPORTANT: Keep jwt_private.pem secret. Only the auth server needs it."
echo "The game server only needs jwt_public.pem to verify tokens."
