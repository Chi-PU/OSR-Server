#!/bin/bash

# OSR Game Server - Simplify Structure Script
# This removes the complex structure and creates a simple, flat layout

set -e

echo "========================================="
echo "Simplifying Project Structure"
echo "========================================="
echo ""

GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

echo -e "${YELLOW}This will simplify your folder structure.${NC}"
echo "Current structure will be flattened to:"
echo ""
echo "  project/"
echo "  ├── server.h, server.cpp        (your code)"
echo "  ├── database.h, user_auth.h     (database)"
echo "  ├── setup_database.sh           (setup)"
echo "  ├── backup_database.sh          (backup)"
echo "  ├── sql/                        (database schema)"
echo "  ├── backups/                    (backups)"
echo "  └── build/                      (compiled files)"
echo ""
read -p "Continue? (y/n) " -n 1 -r
echo
if [[ ! $REPLY =~ ^[Yy]$ ]]; then
    exit 1
fi

echo ""
echo "Step 1: Moving files to root..."

# Move server files if they're in subdirectories
if [ -f "src/core/server.h" ]; then
    mv src/core/server.h ./
    echo -e "${GREEN}✓${NC} Moved server.h to root"
fi

if [ -f "src/core/server.cpp" ]; then
    mv src/core/server.cpp ./
    echo -e "${GREEN}✓${NC} Moved server.cpp to root"
fi

# Move database files
if [ -f "src/database/database.h" ]; then
    mv src/database/database.h ./
    echo -e "${GREEN}✓${NC} Moved database.h to root"
fi

if [ -f "src/auth/user_auth.h" ]; then
    mv src/auth/user_auth.h ./
    echo -e "${GREEN}✓${NC} Moved user_auth.h to root"
fi

# Move scripts
if [ -f "database/scripts/setup_database.sh" ]; then
    mv database/scripts/setup_database.sh ./
    echo -e "${GREEN}✓${NC} Moved setup_database.sh to root"
fi

if [ -f "database/scripts/backup_database.sh" ]; then
    mv database/scripts/backup_database.sh ./
    echo -e "${GREEN}✓${NC} Moved backup_database.sh to root"
fi

echo ""
echo "Step 2: Creating simple folder structure..."

# Create only essential folders
mkdir -p sql
mkdir -p backups
mkdir -p build

# Move schema file
if [ -f "database/schema/osr_database_schema.sql" ]; then
    mv database/schema/osr_database_schema.sql sql/
    echo -e "${GREEN}✓${NC} Moved schema to sql/"
elif [ -f "osr_database_schema.sql" ]; then
    mv osr_database_schema.sql sql/
    echo -e "${GREEN}✓${NC} Moved schema to sql/"
fi

# Move config if it exists
if [ -f "config/db_config.ini" ]; then
    mv config/db_config.ini ./
    echo -e "${GREEN}✓${NC} Moved db_config.ini to root"
fi

echo ""
echo "Step 3: Removing complex directories..."

# Remove old directory structure
rm -rf src/
rm -rf database/
rm -rf config/
rm -rf include/
rm -rf tests/
rm -rf docs/
rm -rf scripts/
rm -rf bin/
rm -rf logs/

echo -e "${GREEN}✓${NC} Removed complex directories"

echo ""
echo "Step 4: Creating simple scripts..."

# Create simple build script
cat > build.sh << 'EOF'
#!/bin/bash
echo "Building OSR Game Server..."
mkdir -p build
cd build
cmake ..
make -j$(nproc)
cd ..
echo "✓ Build complete! Run: ./build/osr_server"
EOF
chmod +x build.sh

# Create simple run script
cat > run.sh << 'EOF'
#!/bin/bash
if [ ! -f "build/osr_server" ]; then
    echo "Building first..."
    ./build.sh
fi
echo "Starting server..."
./build/osr_server
EOF
chmod +x run.sh

echo -e "${GREEN}✓${NC} Created build.sh and run.sh"

echo ""
echo "Step 5: Updating CMakeLists.txt..."

cat > CMakeLists.txt << 'EOF'
cmake_minimum_required(VERSION 3.10)
project(OSRGameServer VERSION 1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find packages
find_package(PostgreSQL REQUIRED)
find_package(OpenSSL REQUIRED)
find_library(PQXX_LIB pqxx REQUIRED)
find_path(PQXX_INCLUDE_DIR pqxx/pqxx REQUIRED)

# Include directories
include_directories(
    ${PostgreSQL_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIR}
    ${PQXX_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Source files
set(SOURCES
    server.cpp
)

set(HEADERS
    server.h
    database.h
    user_auth.h
)

# Create executable
add_executable(osr_server ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(osr_server
    ${PostgreSQL_LIBRARIES}
    ${OPENSSL_LIBRARIES}
    ${PQXX_LIB}
    pthread
)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(osr_server PRIVATE -Wall -Wextra -Wpedantic)
endif()

message(STATUS "OSR Game Server - Build Configuration")
EOF

echo -e "${GREEN}✓${NC} Updated CMakeLists.txt"

echo ""
echo "Step 6: Updating .gitignore..."

cat > .gitignore << 'EOF'
# Database credentials
db_config.ini

# Backups
backups/*.sql.gz

# Build files
build/
osr_server
*.o
*.a
*.so

# CMake
CMakeCache.txt
CMakeFiles/
cmake_install.cmake
Makefile

# IDE
.vscode/
.idea/
*.swp

# OS
.DS_Store

# Logs
*.log

# Temp
*.tmp
*.bak
EOF

echo -e "${GREEN}✓${NC} Updated .gitignore"

echo ""
echo "Step 7: Fixing setup script paths..."

# Fix setup_database.sh to look in sql/ folder
if [ -f "setup_database.sh" ]; then
    sed -i 's|database/schema/osr_database_schema.sql|sql/osr_database_schema.sql|g' setup_database.sh
    sed -i 's|config/db_config.ini|db_config.ini|g' setup_database.sh
    chmod +x setup_database.sh
    echo -e "${GREEN}✓${NC} Fixed setup_database.sh paths"
fi

# Fix backup script
if [ -f "backup_database.sh" ]; then
    sed -i 's|BACKUP_DIR=".*"|BACKUP_DIR="./backups"|g' backup_database.sh
    chmod +x backup_database.sh
    echo -e "${GREEN}✓${NC} Fixed backup_database.sh paths"
fi

# Update server.cpp includes if needed
if [ -f "server.cpp" ]; then
    sed -i 's|#include "../database/database.h"|#include "database.h"|g' server.cpp
    sed -i 's|#include "../auth/user_auth.h"|#include "user_auth.h"|g' server.cpp
    sed -i 's|#include "core/server.h"|#include "server.h"|g' server.cpp
    echo -e "${GREEN}✓${NC} Fixed server.cpp includes"
fi

echo ""
echo "Step 8: Creating simple README..."

cat > QUICK_START.md << 'EOF'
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
EOF

echo -e "${GREEN}✓${NC} Created QUICK_START.md"

echo ""
echo "========================================="
echo -e "${GREEN}✓ Simplification Complete!${NC}"
echo "========================================="
echo ""
echo "Your new simple structure:"
echo ""
ls -1 | grep -v "^build$" | head -20
echo ""
echo "Next steps:"
echo "  1. ./setup_database.sh  - Set up database"
echo "  2. ./build.sh           - Build project"
echo "  3. ./run.sh             - Run server"
echo ""
echo "Read QUICK_START.md for more info!"
echo ""
