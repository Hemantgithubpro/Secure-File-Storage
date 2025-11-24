# Secure File Storage and Sharing System

A robust client-server application implementing secure file storage with end-to-end encryption, user authentication, and fine-grained access control.

## 🔐 Security Features

- **At-Rest Encryption**: AES-256-CBC encryption for all stored files
- **Password Security**: SHA-256 hashing with random salts
- **Access Control Lists (ACL)**: File-level permissions management
- **Secure Communication**: Binary protocol with session management
- **Multi-threaded Server**: Thread-per-client architecture with POSIX sockets

## 🛠️ Tech Stack

- **Language**: C++17
- **Cryptography**: OpenSSL (EVP API)
- **Database**: SQLite3
- **Networking**: POSIX Sockets
- **Build System**: CMake

## 📁 Project Structure

```
try1/
├── CMakeLists.txt              # Build configuration
├── README.md                   # This file
├── db/
│   ├── schema.sql              # Database schema
│   └── secure_storage.db       # SQLite database (created at runtime)
├── data/
│   └── encrypted_files/        # Encrypted file storage
├── include/
│   ├── CryptoManager.h         # Cryptography interface
│   ├── DatabaseManager.h       # Database operations
│   └── Protocol.h              # Network protocol definitions
└── src/
    ├── CryptoManager.cpp       # Encryption/decryption implementation
    ├── DatabaseManager.cpp     # SQLite wrapper
    ├── Protocol.cpp            # Protocol serialization
    ├── Server.cpp              # Multi-threaded server
    └── Client.cpp              # Client application
```

## 📊 Database Schema

### Users Table
- `id`: Primary key
- `username`: Unique username
- `password_hash`: SHA-256 hash of (password + salt)
- `salt`: Random 128-bit salt

### Files Table
- `id`: Primary key
- `filename`: Original filename
- `owner_id`: Foreign key to users
- `file_path_on_disk`: Path to encrypted file
- `encryption_key`: AES-256 key (32 bytes)
- `iv`: Initialization vector (16 bytes)
- `file_size`: Original file size

### Permissions Table
- `id`: Primary key
- `file_id`: Foreign key to files
- `user_id`: Foreign key to users
- `permission_type`: Access type (read/write)

## 🔧 Prerequisites

### Ubuntu/Debian
```bash
sudo apt-get update
sudo apt-get install build-essential cmake libssl-dev libsqlite3-dev
```

### Verify Installation
```bash
openssl version
sqlite3 --version
cmake --version
g++ --version
```

## 🚀 Build Instructions

### 1. Clone/Navigate to Project
```bash
cd /home/hemant_wsl/Coding/InfoSecurity/Project/try1
```

### 2. Create Build Directory
```bash
mkdir -p build
cd build
```

### 3. Configure with CMake
```bash
cmake ..
```

### 4. Compile
```bash
make -j$(nproc)
```

This will create two executables:
- `server` - The file storage server
- `client` - The client application

### 5. Initialize Database
```bash
cd ..
sqlite3 db/secure_storage.db < db/schema.sql
```

## 🎯 Usage

### Starting the Server

```bash
cd build
./server
```

Server runs on `localhost:8080` by default.

**Expected Output:**
```
Server started on port 8080
```

### Running the Client

In a new terminal:

```bash
cd build
./client
```

### Client Menu Options

```
=== Secure File Storage Client ===
1. Register
2. Login
3. Upload File
4. Download File
5. List Files
6. Share File
7. Logout
8. Exit
```

### Example Workflow

#### 1. Register a User
```
Choose option: 1
Username: alice
Password: SecurePass123
Registration successful!
```

#### 2. Login
```
Choose option: 2
Username: alice
Password: SecurePass123
Login successful! Session ID: 1
```

#### 3. Upload a File
```
Choose option: 3
File path: /path/to/document.pdf
Upload successful! File ID: 1
```

#### 4. List Files
```
Choose option: 5

=== Your Files ===
ID    Filename        Size        Ownership
-----------------------------------------------------------
1     document.pdf    2048576     owned
```

#### 5. Share a File
```
Choose option: 6
File ID: 1
Share with username: bob
File shared successfully with bob
```

#### 6. Download a File
```
Choose option: 4
File ID: 1
Output path: downloaded_document.pdf
Download successful! Saved to: downloaded_document.pdf
```

## 🔒 Protocol Design

### Message Format

**Header (9 bytes):**
```
┌─────────┬─────────┬────────────┬────────────────┐
│ Version │ Command │ Session ID │ Payload Length │
│ 1 byte  │ 1 byte  │  4 bytes   │    4 bytes     │
└─────────┴─────────┴────────────┴────────────────┘
```

**Payload (TLV Format):**
```
┌──────┬────────┬───────┐
│ Type │ Length │ Value │
│ 1B   │  4B    │  var  │
└──────┴────────┴───────┘
```

### Commands

| Command | Code | Description |
|---------|------|-------------|
| REGISTER | 0x01 | User registration |
| LOGIN | 0x02 | User authentication |
| UPLOAD | 0x03 | Upload encrypted file |
| DOWNLOAD | 0x04 | Download and decrypt file |
| LIST_FILES | 0x05 | List accessible files |
| SHARE | 0x06 | Grant file access |
| REVOKE | 0x07 | Revoke file access |
| DELETE | 0x08 | Delete file |
| LOGOUT | 0x09 | End session |

### Response Codes

| Code | Value | Meaning |
|------|-------|---------|
| SUCCESS | 0x80 | Operation successful |
| ERROR | 0x81 | General error |
| AUTH_REQUIRED | 0x82 | Authentication needed |
| ACCESS_DENIED | 0x83 | Permission denied |
| NOT_FOUND | 0x84 | Resource not found |

## 🏗️ Architecture Highlights

### CryptoManager Class
- **AES-256-CBC**: File encryption/decryption
- **SHA-256**: Password hashing
- **RAII**: Automatic OpenSSL context management
- **Secure Random**: CSPRNG for keys, IVs, and salts

### DatabaseManager Class
- **Prepared Statements**: SQL injection prevention
- **Transaction Support**: ACID compliance
- **ACL Enforcement**: Permission checks on all operations
- **Foreign Key Constraints**: Referential integrity

### Server Architecture
- **Multi-threaded**: One thread per client connection
- **Session Management**: Thread-safe session tracking
- **Memory Decryption**: Files decrypted in-memory for download
- **Error Handling**: Comprehensive exception handling

### Security Best Practices
- ✅ No plaintext password storage
- ✅ Unique salt per user
- ✅ Files encrypted before disk write
- ✅ Encryption keys stored in database (consider HSM for production)
- ✅ Buffer overflow prevention (vector/RAII)
- ✅ Thread-safe operations (mutex locks)

## 🧪 Testing

### Test User Registration and Login
```bash
# Terminal 1: Start server
./server

# Terminal 2: Run client
./client
# Register user -> Login -> Verify session
```

### Test File Upload/Download
```bash
# Create test file
echo "Confidential Data" > test.txt

# Upload via client
# Download via client
# Compare files
diff test.txt downloaded_test.txt
```

### Test Access Control
```bash
# User A uploads file
# User A shares with User B
# User B logs in and downloads
# User C (no permission) attempts download -> should fail
```

## 🐛 Troubleshooting

### Build Errors

**OpenSSL not found:**
```bash
sudo apt-get install libssl-dev
```

**SQLite3 not found:**
```bash
sudo apt-get install libsqlite3-dev
```

### Runtime Errors

**Cannot open database:**
```bash
# Initialize schema
cd /home/hemant_wsl/Coding/InfoSecurity/Project/try1
sqlite3 db/secure_storage.db < db/schema.sql
```

**Connection refused:**
```bash
# Ensure server is running
ps aux | grep server
# Check firewall
sudo ufw status
```

**Permission denied on data directory:**
```bash
chmod 755 data/encrypted_files
```

## 📚 Code Quality

- **C++17 Features**: `std::optional`, `std::filesystem`, structured bindings
- **RAII**: Smart pointers, custom deleters
- **Const Correctness**: Immutable by default
- **Error Handling**: Exceptions with strong guarantee
- **Documentation**: Doxygen-style comments

## 🔮 Future Enhancements

- [ ] TLS/SSL for network encryption
- [ ] Key derivation functions (PBKDF2/Argon2)
- [ ] Hardware Security Module (HSM) integration
- [ ] File versioning
- [ ] Compression before encryption
- [ ] Audit logging
- [ ] Web-based client interface
- [ ] Distributed storage backend

## 📄 License

Educational project for Information Security coursework.

## 👥 Author

Systems Architecture and Security Engineering Project

---

**Note**: This is a learning project. For production use, consider additional hardening:
- Use authenticated encryption (AES-GCM)
- Implement rate limiting
- Add input validation and sanitization
- Use secure key management (KMS/HSM)
- Enable TLS for network communication
- Implement comprehensive logging and monitoring
