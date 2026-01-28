# OSR Gacha Game Server - Database Setup Guide

A secure PostgreSQL database setup for an online gacha game server with emphasis on user data collection and security.

## 🔒 Security Features

- **Password Security**: Custom salt + SHA-256 + PBKDF2 (100,000 iterations)
- **Audit Logging**: All sensitive operations logged
- **Database User Isolation**: Application uses limited-privilege user
- **Encrypted Storage**: PostgreSQL encryption support
- **Automated Backups**: Daily backup script with retention
- **SQL Injection Prevention**: Parameterized queries via libpqxx
- **Connection Security**: SSL support for remote connections

## 📋 Prerequisites

### System Requirements
- Ubuntu 22.04+ or Debian-based Linux
- PostgreSQL 14+
- C++17 compatible compiler (GCC 9+ or Clang 10+)
- CMake 3.10+
- OpenSSL 1.1+

### Install Dependencies

```bash
# Update package list
sudo apt update

# Install PostgreSQL
sudo apt install postgresql postgresql-contrib libpq-dev

# Install C++ development tools
sudo apt install build-essential cmake git

# Install libpqxx (PostgreSQL C++ library)
sudo apt install libpqxx-dev

# Install OpenSSL development libraries
sudo apt install libssl-dev

# Install additional tools
sudo apt install openssl
```

## 🚀 Quick Start

### 1. Set Up Database

```bash
# Make setup script executable
chmod +x setup_database.sh

# Run setup script (creates database, user, and schema)
./setup_database.sh
```

This script will:
- Create the `osr_game` database
- Create a dedicated `osr_app` user with limited privileges
- Generate a secure random password
- Set up all tables and relationships
- Configure security settings
- Create `db_config.ini` with credentials

**⚠️ IMPORTANT**: Add `db_config.ini` to `.gitignore` immediately!

```bash
echo "db_config.ini" >> .gitignore
```

### 2. Verify Database Setup

```bash
# Connect to database
psql -U osr_app -d osr_game -h localhost

# Inside psql, verify tables:
\dt

# Check admin user was created:
SELECT Name, Country, Server FROM Users;

# Exit psql
\q
```

### 3. Build the Server

```bash
# Create build directory
mkdir build && cd build

# Configure with CMake
cmake ..

# Build
make

# Run server
./osr_server
```

## 📊 Database Schema Overview

### Core Tables

**Users**: Authentication and profile data
- UserID (PK), Name, Password (hashed), Salt, Country, Server, CreateTime
- Passwords: SHA-256 + PBKDF2 with 100,000 iterations

**Characters**: Player-owned character instances
- CharID (PK), UserID (FK), CCharID (FK), TimeAquire

**Items**: Player-owned item instances
- ItemID (PK), UserID (FK), CItemID (FK), Amount

**Currency**: Player currency balances
- CurrencyID (PK), UserID (FK), SJades, Stamina, Credits, OShards

**Transactions**: Purchase history and audit trail
- TransID (PK), UserID (FK), BundleID (FK), Time, Status, Type

**Battles**: Combat session records
- BattleID (PK), UserID (FK), PartyID (FK), BuffID (FK), TimeStart, TimeEnd, Status, Mode

**AuditLog**: Security audit trail
- AuditID (PK), UserID (FK), Action, TableName, RecordID, OldValue, NewValue, IPAddress, Timestamp

### Catalog Tables (Game Content)

**CatalogCharacters**: Character templates
- CCharID (PK), Name, Rarity, Path, Type

**CatalogItems**: Item templates
- CItemID (PK), Effect

**Bundles**: Purchasable packages
- BundleID (PK), Amount, Type

### Security Features

**Audit Triggers**: Automatically log changes to sensitive tables
**Views**: Safe data access without exposing sensitive fields
**Indexes**: Optimized for common queries
**Constraints**: Data integrity enforcement

## 🔐 Security Best Practices

### Password Management

```cpp
// Register new user (password is automatically hashed)
int userId = auth.registerUser("username", "password123", "US", "main");

// Authenticate user
int authId = auth.authenticateUser("username", "password123");
if (authId != -1) {
    // Login successful
}

// Change password
bool success = auth.changePassword(userId, "oldpass", "newpass");
```

### Database Access

```cpp
// Initialize database
OSR::Database db("db_config.ini");

// Execute transaction safely
db.executeTransaction([&](pqxx::work& txn) {
    // Use parameterized queries to prevent SQL injection
    auto result = txn.exec_params(
        "SELECT * FROM Users WHERE UserID = $1",
        userId
    );
    return result;
});
```

### Connection String Format

```
postgresql://osr_app:PASSWORD@localhost:5432/osr_game
```

## 💾 Backup & Recovery

### Set Up Automated Backups

```bash
# Make backup script executable
chmod +x backup_database.sh

# Test backup manually
./backup_database.sh

# Add to crontab for daily backups at 2 AM
crontab -e

# Add this line:
0 2 * * * /path/to/backup_database.sh >> /path/to/backup.log 2>&1
```

### Restore from Backup

```bash
# List available backups
ls -lh backups/

# Restore from backup
gunzip -c backups/osr_backup_20240128_020000.sql.gz | sudo -u postgres psql osr_game
```

## 🔧 Configuration

### Database Configuration (`db_config.ini`)

```ini
[database]
host = localhost
port = 5432
database = osr_game
user = osr_app
password = YOUR_GENERATED_PASSWORD

[security]
ssl_mode = prefer
connect_timeout = 10
max_connections = 20

[backup]
backup_dir = ./backups
retention_days = 30
```

### PostgreSQL Tuning

For production deployment, edit `/etc/postgresql/*/main/postgresql.conf`:

```conf
# Memory settings
shared_buffers = 256MB
effective_cache_size = 1GB
work_mem = 16MB

# Connection settings
max_connections = 100

# Security settings
ssl = on
password_encryption = scram-sha-256

# Logging
logging_collector = on
log_statement = 'mod'  # Log INSERT, UPDATE, DELETE
```

Restart PostgreSQL after changes:
```bash
sudo systemctl restart postgresql
```

## 🌐 Remote Access (Production)

### Enable Remote Connections

Edit `/etc/postgresql/*/main/postgresql.conf`:
```conf
listen_addresses = '*'
```

Edit `/etc/postgresql/*/main/pg_hba.conf`:
```conf
# Allow remote connections with SSL
hostssl    osr_game    osr_app    0.0.0.0/0    scram-sha-256
```

Restart PostgreSQL:
```bash
sudo systemctl restart postgresql
```

### Configure Firewall

```bash
# Allow PostgreSQL port
sudo ufw allow 5432/tcp

# Or restrict to specific IP
sudo ufw allow from YOUR_SERVER_IP to any port 5432
```

## 📈 Monitoring & Maintenance

### Check Database Size

```sql
SELECT pg_size_pretty(pg_database_size('osr_game'));
```

### View Active Connections

```sql
SELECT * FROM pg_stat_activity WHERE datname = 'osr_game';
```

### Analyze Query Performance

```sql
EXPLAIN ANALYZE SELECT * FROM Users WHERE Name = 'username';
```

### Vacuum and Analyze

```bash
# Run as postgres user
sudo -u postgres psql osr_game -c "VACUUM ANALYZE;"
```

## 🐛 Troubleshooting

### Can't Connect to Database

```bash
# Check if PostgreSQL is running
sudo systemctl status postgresql

# Check logs
sudo tail -f /var/log/postgresql/postgresql-*-main.log

# Verify connection settings
psql -U osr_app -d osr_game -h localhost
```

### Permission Denied

```bash
# Check user permissions
sudo -u postgres psql osr_game -c "\du"

# Grant necessary permissions
sudo -u postgres psql osr_game -c "GRANT ALL PRIVILEGES ON ALL TABLES IN SCHEMA public TO osr_app;"
```

### Build Errors

```bash
# Check if libpqxx is installed
pkg-config --modversion libpqxx

# If missing, install it
sudo apt install libpqxx-dev

# Clean and rebuild
cd build
make clean
cmake ..
make
```

## 📚 API Usage Examples

### User Registration

```cpp
OSR::Database db("db_config.ini");
OSR::UserAuth auth(db);

try {
    int userId = auth.registerUser("player123", "SecurePass!23", "US", "main");
    std::cout << "User registered with ID: " << userId << std::endl;
} catch (const std::exception& e) {
    std::cerr << "Registration failed: " << e.what() << std::endl;
}
```

### User Login

```cpp
int userId = auth.authenticateUser("player123", "SecurePass!23");
if (userId != -1) {
    auto userInfo = auth.getUserInfo(userId);
    std::cout << "Welcome, " << userInfo.name << "!" << std::endl;
} else {
    std::cout << "Invalid credentials" << std::endl;
}
```

### Add Currency

```cpp
db.executeTransaction([&](pqxx::work& txn) {
    txn.exec_params(
        "UPDATE Currency SET SJades = SJades + $1 WHERE UserID = $2",
        100, userId
    );
});
```

### Record Gacha Pull

```cpp
db.executeTransaction([&](pqxx::work& txn) {
    // Add character to user's collection
    auto result = txn.exec_params(
        "INSERT INTO Characters (UserID, CCharID) VALUES ($1, $2) RETURNING CharID",
        userId, catalogCharId
    );
    
    int charId = result[0][0].as<int>();
    
    // Record in gacha history
    txn.exec_params(
        "INSERT INTO GachaHistory (UserID, CharacterID) VALUES ($1, $2)",
        userId, charId
    );
});
```

## 📝 Next Steps

1. **Change Default Admin Password**
   ```sql
   UPDATE Users SET Password = 'new_hashed_password', Salt = 'new_salt' WHERE Name = 'admin';
   ```

2. **Set Up SSL Certificates** for production

3. **Configure Rate Limiting** for API endpoints

4. **Implement Session Management** (JWT tokens recommended)

5. **Set Up Monitoring** (Prometheus + Grafana)

6. **Enable Connection Pooling** (PgBouncer recommended)

7. **Implement Data Encryption at Rest** for sensitive fields

8. **Set Up Read Replicas** for scaling

## 📞 Support

For issues or questions:
- Check PostgreSQL logs: `/var/log/postgresql/`
- Review audit logs: `SELECT * FROM AuditLog ORDER BY Timestamp DESC LIMIT 100;`
- Enable query logging in postgresql.conf for debugging

## 📄 License

This is a reference implementation for educational purposes. Modify as needed for your production environment.

---

**⚠️ Security Reminder**: Always use HTTPS in production, keep dependencies updated, and regularly review audit logs for suspicious activity.
