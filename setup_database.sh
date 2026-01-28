#!/bin/bash

# OSR Database Setup Script
# Run this script to set up your database with security best practices

set -e  # Exit on error

echo "==================================="
echo "OSR Database Setup Script"
echo "==================================="

# Database configuration
DB_NAME="osr_game"
DB_USER="osr_app"
DB_PASSWORD=""  # Will be generated
DB_HOST="localhost"
DB_PORT="5432"

# Generate a secure random password
DB_PASSWORD=$(openssl rand -base64 32)

echo ""
echo "Step 1: Creating database and user..."
sudo -u postgres psql <<EOF
-- Create database
CREATE DATABASE $DB_NAME;

-- Create application user with limited privileges
CREATE USER $DB_USER WITH PASSWORD '$DB_PASSWORD';

-- Grant connection to database
GRANT CONNECT ON DATABASE $DB_NAME TO $DB_USER;

-- Connect to the database
\c $DB_NAME

-- Grant schema usage
GRANT USAGE ON SCHEMA public TO $DB_USER;

-- Grant table privileges (will apply to future tables)
ALTER DEFAULT PRIVILEGES IN SCHEMA public GRANT SELECT, INSERT, UPDATE, DELETE ON TABLES TO $DB_USER;
ALTER DEFAULT PRIVILEGES IN SCHEMA public GRANT USAGE, SELECT ON SEQUENCES TO $DB_USER;

EOF

echo "✓ Database and user created"

echo ""
echo "Step 2: Running schema creation..."
sudo -u postgres psql -d $DB_NAME -f sql/osr_database_schema.sql

echo "✓ Schema created"

echo ""
echo "Step 3: Setting up permissions..."
sudo -u postgres psql -d $DB_NAME <<EOF
-- Grant permissions on existing tables
GRANT SELECT, INSERT, UPDATE, DELETE ON ALL TABLES IN SCHEMA public TO $DB_USER;
GRANT USAGE, SELECT ON ALL SEQUENCES IN SCHEMA public TO $DB_USER;

-- Revoke direct access to sensitive columns (use functions instead)
-- Users can't directly read passwords and salts
REVOKE SELECT (Password, Salt) ON Users FROM $DB_USER;

EOF

echo "✓ Permissions configured"

echo ""
echo "Step 4: Configuring PostgreSQL security..."

# Backup original pg_hba.conf
PG_VERSION=$(ls /etc/postgresql/ | head -n1)
sudo cp /etc/postgresql/$PG_VERSION/main/pg_hba.conf /etc/postgresql/$PG_VERSION/main/pg_hba.conf.backup

# Configure PostgreSQL to use password authentication
sudo -u postgres bash <<'EOF'
PG_VERSION=$(ls /etc/postgresql/)
HBA_FILE="/etc/postgresql/$PG_VERSION/main/pg_hba.conf"

# Add our application user with md5 authentication
echo "# OSR Game Application" >> $HBA_FILE
echo "local   osr_game        osr_app                                 md5" >> $HBA_FILE
echo "host    osr_game        osr_app         127.0.0.1/32            md5" >> $HBA_FILE
echo "host    osr_game        osr_app         ::1/128                 md5" >> $HBA_FILE
EOF

echo "✓ Security configured"

echo ""
echo "Step 5: Restarting PostgreSQL..."
sudo systemctl restart postgresql

echo "✓ PostgreSQL restarted"

echo ""
echo "Step 6: Creating configuration file..."
cat > db_config.ini <<EOF
[database]
host = $DB_HOST
port = $DB_PORT
database = $DB_NAME
user = $DB_USER
password = $DB_PASSWORD

[security]
# Enable SSL in production
ssl_mode = prefer
# Connection timeout (seconds)
connect_timeout = 10
# Maximum connection pool size
max_connections = 20

[backup]
backup_dir = ./backups
retention_days = 30
EOF

chmod 600 db_config.ini

echo "✓ Configuration saved to db_config.ini"

echo ""
echo "==================================="
echo "Setup Complete!"
echo "==================================="
echo ""
echo "Database credentials saved to: db_config.ini"
echo "⚠️  IMPORTANT: Keep this file secure! Add it to .gitignore"
echo ""
echo "Database: $DB_NAME"
echo "User: $DB_USER"
echo "Host: $DB_HOST:$DB_PORT"
echo ""
echo "Connection string for C++:"
echo "postgresql://$DB_USER:$DB_PASSWORD@$DB_HOST:$DB_PORT/$DB_NAME"
echo ""
echo "Next steps:"
echo "1. Add db_config.ini to .gitignore"
echo "2. Change the admin user password in the database"
echo "3. Set up automated backups (see backup_script.sh)"
echo "4. Test connection with: psql -U $DB_USER -d $DB_NAME -h localhost"
echo ""
