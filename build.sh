#!/bin/bash

# Build script for Secure File Storage System
# This script automates the build process

set -e  # Exit on error

echo "====================================="
echo "Secure File Storage System - Build"
echo "====================================="
echo ""

# Color codes
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Check dependencies
echo "Checking dependencies..."

command -v cmake >/dev/null 2>&1 || {
    echo -e "${RED}ERROR: cmake is not installed${NC}"
    echo "Install with: sudo apt-get install cmake"
    exit 1
}

command -v g++ >/dev/null 2>&1 || {
    echo -e "${RED}ERROR: g++ is not installed${NC}"
    echo "Install with: sudo apt-get install build-essential"
    exit 1
}

# Check OpenSSL
if ! pkg-config --exists openssl; then
    echo -e "${RED}ERROR: OpenSSL development files not found${NC}"
    echo "Install with: sudo apt-get install libssl-dev"
    exit 1
fi

# Check SQLite3
if ! pkg-config --exists sqlite3; then
    echo -e "${RED}ERROR: SQLite3 development files not found${NC}"
    echo "Install with: sudo apt-get install libsqlite3-dev"
    exit 1
fi

echo -e "${GREEN}All dependencies found!${NC}"
echo ""

# Create build directory
echo "Creating build directory..."
mkdir -p build
cd build

# Configure
echo "Configuring with CMake..."
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
echo "Compiling..."
make -j$(nproc)

echo ""
echo -e "${GREEN}Build successful!${NC}"
echo ""
echo "Executables created:"
echo "  - build/server"
echo "  - build/client"
echo ""

# Initialize database
cd ..
if [ ! -f "db/secure_storage.db" ]; then
    echo "Initializing database..."
    mkdir -p db
    sqlite3 db/secure_storage.db < db/schema.sql
    echo -e "${GREEN}Database initialized!${NC}"
else
    echo -e "${YELLOW}Database already exists, skipping initialization${NC}"
fi

# Create data directory
mkdir -p data/encrypted_files

echo ""
echo "====================================="
echo "Setup Complete!"
echo "====================================="
echo ""
echo "To run the server:"
echo "  cd build && ./server"
echo ""
echo "To run the client (in another terminal):"
echo "  cd build && ./client"
echo ""
