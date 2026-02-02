import os
import hashlib
import secrets
import time
import configparser
from datetime import datetime, timedelta, timezone

import jwt
import psycopg2
import psycopg2.extras
import uvicorn
from fastapi import FastAPI, HTTPException, Depends, Header
from pydantic import BaseModel, Field

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def load_db_config(path: str | None = None) -> dict:
    path = path or os.path.join(BASE_DIR, "db_config.ini")
    cfg = configparser.ConfigParser()
    cfg.read(path)
    return {
        "host": cfg.get("database", "host", fallback="localhost"),
        "port": cfg.getint("database", "port", fallback=5432),
        "dbname": cfg.get("database", "database", fallback="osr_game"),
        "user": cfg.get("database", "user", fallback="osr_app"),
        "password": cfg.get("database", "password"),
    }

DB_CFG = load_db_config()

CERT_DIR = os.path.join(BASE_DIR, "certs")
JWT_PRIVATE_KEY_PATH = os.path.join(CERT_DIR, "jwt_private.pem")
JWT_PUBLIC_KEY_PATH = os.path.join(CERT_DIR, "jwt_public.pem")
SSL_CERT_PATH = os.path.join(CERT_DIR, "server.crt")
SSL_KEY_PATH = os.path.join(CERT_DIR, "server.key")

ACCESS_TOKEN_EXPIRE_MINUTES = 15
REFRESH_TOKEN_EXPIRE_DAYS = 7

def _load_key(path: str) -> str:
    with open(path, "r") as f:
        return f.read()

JWT_PRIVATE_KEY = _load_key(JWT_PRIVATE_KEY_PATH)
JWT_PUBLIC_KEY = _load_key(JWT_PUBLIC_KEY_PATH)

# ---------------------------------------------------------------------------
# Database helpers
# ---------------------------------------------------------------------------

def get_conn():
    return psycopg2.connect(**DB_CFG)

def ensure_refresh_tokens_table():
    """Create refresh_tokens table if it doesn't exist."""
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute("""
                CREATE TABLE IF NOT EXISTS refresh_tokens (
                    id SERIAL PRIMARY KEY,
                    user_id INTEGER NOT NULL REFERENCES "users"("userid") ON DELETE CASCADE,
                    token VARCHAR(256) UNIQUE NOT NULL,
                    expires_at TIMESTAMP WITH TIME ZONE NOT NULL,
                    revoked BOOLEAN DEFAULT FALSE,
                    created_at TIMESTAMP WITH TIME ZONE DEFAULT NOW()
                );
                CREATE INDEX IF NOT EXISTS idx_refresh_tokens_token
                    ON refresh_tokens(token);
                CREATE INDEX IF NOT EXISTS idx_refresh_tokens_user_id
                    ON refresh_tokens(user_id);
            """)
        conn.commit()

# ---------------------------------------------------------------------------
# Password hashing — matches existing C++ UserAuth logic
# ---------------------------------------------------------------------------

def hash_password(password: str, salt: str) -> str:
    """Replicate the C++ UserAuth hashing: SHA256(salt+password+salt) then PBKDF2."""
    salted = salt + password + salt
    first_hash = hashlib.sha256(salted.encode()).hexdigest()
    derived = hashlib.pbkdf2_hmac(
        "sha256",
        first_hash.encode(),
        salt.encode(),
        100000,
        dklen=32,
    )
    return derived.hex()

def generate_salt(length: int = 32) -> str:
    return secrets.token_hex(length)

# ---------------------------------------------------------------------------
# JWT helpers
# ---------------------------------------------------------------------------

def create_access_token(user_id: int, username: str) -> str:
    now = datetime.now(timezone.utc)
    payload = {
        "sub": user_id,
        "username": username,
        "iat": now,
        "exp": now + timedelta(minutes=ACCESS_TOKEN_EXPIRE_MINUTES),
        "type": "access",
    }
    return jwt.encode(payload, JWT_PRIVATE_KEY, algorithm="RS256")

def create_refresh_token(user_id: int) -> tuple[str, datetime]:
    token = secrets.token_urlsafe(64)
    expires_at = datetime.now(timezone.utc) + timedelta(days=REFRESH_TOKEN_EXPIRE_DAYS)
    with get_conn() as conn:
        with conn.cursor() as cur:
            cur.execute(
                "INSERT INTO refresh_tokens (user_id, token, expires_at) VALUES (%s, %s, %s)",
                (user_id, token, expires_at),
            )
        conn.commit()
    return token, expires_at

def verify_access_token(token: str) -> dict:
    try:
        payload = jwt.decode(token, JWT_PUBLIC_KEY, algorithms=["RS256"])
        if payload.get("type") != "access":
            raise HTTPException(status_code=401, detail="Invalid token type")
        return payload
    except jwt.ExpiredSignatureError:
        raise HTTPException(status_code=401, detail="Token expired")
    except jwt.InvalidTokenError as e:
        raise HTTPException(status_code=401, detail=f"Invalid token: {e}")

# ---------------------------------------------------------------------------
# Request / Response models
# ---------------------------------------------------------------------------

class RegisterRequest(BaseModel):
    username: str = Field(min_length=1, max_length=64)
    password: str = Field(min_length=8, max_length=128)
    country: str = ""
    server: str = "main"

class LoginRequest(BaseModel):
    username: str
    password: str

class RefreshRequest(BaseModel):
    refresh_token: str

class AuthResponse(BaseModel):
    success: bool
    message: str
    user_id: int | None = None
    access_token: str | None = None
    refresh_token: str | None = None
    expires_in: int | None = None

# ---------------------------------------------------------------------------
# Dependency: extract user from Authorization header
# ---------------------------------------------------------------------------

def get_current_user(authorization: str = Header()) -> dict:
    if not authorization.startswith("Bearer "):
        raise HTTPException(status_code=401, detail="Invalid authorization header")
    token = authorization[7:]
    return verify_access_token(token)

# ---------------------------------------------------------------------------
# FastAPI application
# ---------------------------------------------------------------------------

app = FastAPI(title="OSR Auth Server", version="1.0.0")

@app.on_event("startup")
def startup():
    ensure_refresh_tokens_table()

@app.post("/register", response_model=AuthResponse)
def register(req: RegisterRequest):
    salt = generate_salt()
    final_hash = hash_password(req.password, salt)

    try:
        with get_conn() as conn:
            with conn.cursor(cursor_factory=psycopg2.extras.DictCursor) as cur:
                # Check if username already exists
                cur.execute('SELECT COUNT(*) FROM "users" WHERE "name" = %s', (req.username,))
                if cur.fetchone()[0] > 0:
                    raise HTTPException(status_code=409, detail="Username already exists")

                # Insert user
                cur.execute(
                    'INSERT INTO "users" ("name", "password", "salt", "country", "server") '
                    "VALUES (%s, %s, %s, %s, %s) RETURNING \"userid\"",
                    (req.username, final_hash, salt, req.country, req.server),
                )
                user_id = cur.fetchone()[0]

                # Initialize currency
                cur.execute(
                    'INSERT INTO "currency" ("userid", "sjades", "stamina", "credits", "oshards") '
                    "VALUES (%s, 0, 100, 1000, 0)",
                    (user_id,),
                )
            conn.commit()
    except HTTPException:
        raise
    except Exception as e:
        raise HTTPException(status_code=500, detail=f"Registration failed: {e}")

    access_token = create_access_token(user_id, req.username)
    refresh_token, _ = create_refresh_token(user_id)

    return AuthResponse(
        success=True,
        message="Registration successful",
        user_id=user_id,
        access_token=access_token,
        refresh_token=refresh_token,
        expires_in=ACCESS_TOKEN_EXPIRE_MINUTES * 60,
    )

@app.post("/login", response_model=AuthResponse)
def login(req: LoginRequest):
    try:
        with get_conn() as conn:
            with conn.cursor(cursor_factory=psycopg2.extras.DictCursor) as cur:
                cur.execute(
                    'SELECT "userid", "password", "salt" FROM "users" WHERE "name" = %s',
                    (req.username,),
                )
                row = cur.fetchone()
    except Exception as e:
        raise HTTPException(status_code=500, detail=f"Database error: {e}")

    if row is None:
        raise HTTPException(status_code=401, detail="Invalid username or password")

    user_id = row["userid"]
    stored_hash = row["password"]
    salt = row["salt"]

    computed_hash = hash_password(req.password, salt)

    if not secrets.compare_digest(computed_hash, stored_hash):
        raise HTTPException(status_code=401, detail="Invalid username or password")

    access_token = create_access_token(user_id, req.username)
    refresh_token, _ = create_refresh_token(user_id)

    return AuthResponse(
        success=True,
        message="Login successful",
        user_id=user_id,
        access_token=access_token,
        refresh_token=refresh_token,
        expires_in=ACCESS_TOKEN_EXPIRE_MINUTES * 60,
    )

@app.post("/refresh", response_model=AuthResponse)
def refresh(req: RefreshRequest):
    try:
        with get_conn() as conn:
            with conn.cursor(cursor_factory=psycopg2.extras.DictCursor) as cur:
                cur.execute(
                    "SELECT rt.id, rt.user_id, rt.expires_at, rt.revoked, u.\"name\" "
                    "FROM refresh_tokens rt "
                    'JOIN "users" u ON u."userid" = rt.user_id '
                    "WHERE rt.token = %s",
                    (req.refresh_token,),
                )
                row = cur.fetchone()

                if row is None:
                    raise HTTPException(status_code=401, detail="Invalid refresh token")

                if row["revoked"]:
                    raise HTTPException(status_code=401, detail="Refresh token revoked")

                if row["expires_at"].replace(tzinfo=timezone.utc) < datetime.now(timezone.utc):
                    raise HTTPException(status_code=401, detail="Refresh token expired")

                user_id = row["user_id"]
                username = row["name"]

                # Revoke the old refresh token (rotate)
                cur.execute(
                    "UPDATE refresh_tokens SET revoked = TRUE WHERE id = %s",
                    (row["id"],),
                )
            conn.commit()
    except HTTPException:
        raise
    except Exception as e:
        raise HTTPException(status_code=500, detail=f"Database error: {e}")

    access_token = create_access_token(user_id, username)
    new_refresh_token, _ = create_refresh_token(user_id)

    return AuthResponse(
        success=True,
        message="Token refreshed",
        user_id=user_id,
        access_token=access_token,
        refresh_token=new_refresh_token,
        expires_in=ACCESS_TOKEN_EXPIRE_MINUTES * 60,
    )

@app.post("/logout")
def logout(user: dict = Depends(get_current_user)):
    """Revoke all refresh tokens for the authenticated user."""
    user_id = user["sub"]
    try:
        with get_conn() as conn:
            with conn.cursor() as cur:
                cur.execute(
                    "UPDATE refresh_tokens SET revoked = TRUE WHERE user_id = %s AND revoked = FALSE",
                    (user_id,),
                )
            conn.commit()
    except Exception as e:
        raise HTTPException(status_code=500, detail=f"Logout failed: {e}")

    return {"success": True, "message": "All sessions revoked"}

@app.get("/verify")
def verify_token(user: dict = Depends(get_current_user)):
    """Verify an access token is valid. Useful for debugging."""
    return {
        "valid": True,
        "user_id": user["sub"],
        "username": user["username"],
        "expires": user["exp"],
    }

# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------

if __name__ == "__main__":
    uvicorn.run(
        "app:app",
        host="0.0.0.0",
        port=8443,
        ssl_certfile=SSL_CERT_PATH,
        ssl_keyfile=SSL_KEY_PATH,
    )
