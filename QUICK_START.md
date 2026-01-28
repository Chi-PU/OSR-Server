# OSR Game Server - Quick Start

## Your Simple Project Structure

```
osr-game-server/
├── server.h, server.cpp        # Your server code
├── database.h                  # Database connection
├── user_auth.h                 # User authentication
├── setup_database.sh           # Database setup
├── backup_database.sh          # Database backup
├── build.sh                    # Build script
├── run.sh                      # Run script
├── CMakeLists.txt              # Build config
├── sql/                        # Database schema
│   └── osr_database_schema.sql
├── backups/                    # Database backups
└── build/                      # Compiled files
```

## Setup (First Time)

```bash
# 1. Set up database
./setup_database.sh

# 2. Build
./build.sh

# 3. Run
./run.sh
```

## Daily Commands

- **Build:** `./build.sh`
- **Run:** `./run.sh`
- **Backup:** `./backup_database.sh`
- **Connect to DB:** `psql -U osr_app -d osr_game -h localhost`

## Important Files

- `db_config.ini` - Database credentials (NEVER commit this!)
- `sql/osr_database_schema.sql` - Database structure
- `.gitignore` - Protects sensitive files

## Adding New Code

Just create new `.h` and `.cpp` files in the root, then:

1. Add them to `CMakeLists.txt` in the SOURCES or HEADERS section
2. Run `./build.sh`

That's it!
