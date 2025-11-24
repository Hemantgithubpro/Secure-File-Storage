# Architecture Overview

## Secure File Storage and Sharing System

### System Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                         CLIENT TIER                              │
├─────────────────────────────────────────────────────────────────┤
│  ┌──────────────┐                                                │
│  │   Client.cpp │  - User Interface (CLI)                        │
│  │              │  - Request Builder                             │
│  │              │  - Response Handler                            │
│  └──────┬───────┘                                                │
│         │                                                         │
│         │ (Protocol Messages over TCP)                           │
│         │                                                         │
└─────────┼─────────────────────────────────────────────────────────┘
          │
          │ TCP Socket (Port 8080)
          │
┌─────────▼─────────────────────────────────────────────────────────┐
│                        SERVER TIER                                 │
├────────────────────────────────────────────────────────────────────┤
│  ┌──────────────┐                                                  │
│  │  Server.cpp  │  - Multi-threaded Socket Server                 │
│  │              │  - Session Management                            │
│  │              │  - Request Routing                               │
│  └──────┬───────┘                                                  │
│         │                                                           │
│         ├──────────────────┬──────────────────┬──────────────────┐ │
│         │                  │                  │                  │ │
│  ┌──────▼───────┐  ┌───────▼──────┐  ┌────────▼─────┐           │ │
│  │DatabaseManager│  │CryptoManager │  │Protocol.cpp  │           │ │
│  │              │  │              │  │              │           │ │
│  │- User Auth   │  │- AES-256 CBC │  │- Serializer  │           │ │
│  │- File ACL    │  │- SHA-256     │  │- Deserializer│           │ │
│  │- Permissions │  │- Key Gen     │  │- TLV Parser  │           │ │
│  └──────┬───────┘  └───────┬──────┘  └──────────────┘           │ │
│         │                  │                                      │ │
└─────────┼──────────────────┼──────────────────────────────────────┘
          │                  │
          │                  │
┌─────────▼──────────────────▼──────────────────────────────────────┐
│                       STORAGE TIER                                 │
├────────────────────────────────────────────────────────────────────┤
│  ┌─────────────────┐              ┌──────────────────┐            │
│  │  SQLite Database │              │ Encrypted Files  │            │
│  │                 │              │                  │            │
│  │ - users         │              │ /data/encrypted_ │            │
│  │ - files         │              │      files/      │            │
│  │ - permissions   │              │                  │            │
│  └─────────────────┘              │ (AES-256-CBC)    │            │
│                                    └──────────────────┘            │
└────────────────────────────────────────────────────────────────────┘
```

---

## Component Details

### 1. CryptoManager

**Responsibility:** Cryptographic operations using OpenSSL

**Key Methods:**
```cpp
bool encryptFile(inputPath, outputPath, key, iv)
bool decryptFile(inputPath, outputPath, key, iv)
vector<uint8_t> decryptFileToMemory(inputPath, key, iv)
static vector<uint8_t> generateKey()       // AES-256 (32 bytes)
static vector<uint8_t> generateIV()        // 128-bit (16 bytes)
static vector<uint8_t> generateSalt()      // 128-bit (16 bytes)
static string hashPassword(password, salt) // SHA-256
```

**Security Features:**
- RAII for OpenSSL context management
- Automatic resource cleanup
- Streaming encryption (4KB chunks)
- No plaintext in memory during file operations

**Implementation Highlights:**
```cpp
// EVP API for FIPS compliance
EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), nullptr, key, iv);
EVP_EncryptUpdate(ctx, outBuf, &outLen, inBuf, inLen);
EVP_EncryptFinal_ex(ctx, outBuf, &outLen);
```

---

### 2. DatabaseManager

**Responsibility:** SQLite database operations and ACL enforcement

**Key Methods:**
```cpp
// User Management
int registerUser(username, passwordHash, salt)
optional<User> authenticateUser(username, passwordHash)
optional<User> getUserById(userId)

// File Management
int addFile(filename, ownerId, path, key, iv, size)
optional<FileMetadata> getFileById(fileId)
vector<FileMetadata> getAccessibleFiles(userId)

// Access Control
bool grantPermission(fileId, userId, ownerId)
bool revokePermission(fileId, userId, ownerId)
bool hasAccess(fileId, userId)
```

**Security Features:**
- Prepared statements (SQL injection prevention)
- Foreign key constraints
- ACL verification on all file operations
- Owner-only permission management

**Database Schema:**
```sql
users (id, username, password_hash, salt)
files (id, filename, owner_id, file_path_on_disk, encryption_key, iv, file_size)
permissions (id, file_id, user_id, permission_type)
```

---

### 3. Protocol Layer

**Responsibility:** Network message serialization/deserialization

**Message Structure:**
```
┌─────────────────────────────────────────┐
│ Header (9 bytes)                        │
│  - Version (1)                          │
│  - Command (1)                          │
│  - Session ID (4)                       │
│  - Payload Length (4)                   │
├─────────────────────────────────────────┤
│ Payload (TLV fields)                    │
│  - Type (1)                             │
│  - Length (4)                           │
│  - Value (variable)                     │
└─────────────────────────────────────────┘
```

**Key Classes:**
```cpp
struct MessageHeader {
    uint8_t version;
    Command command;
    uint32_t sessionId;
    uint32_t payloadLength;
    vector<uint8_t> serialize();
    static MessageHeader deserialize(data);
};

struct Field {
    FieldType type;
    vector<uint8_t> value;
    static Field fromString(type, str);
    static Field fromInt(type, val);
};

struct Message {
    MessageHeader header;
    vector<Field> fields;
    vector<uint8_t> serialize();
    static Message deserialize(data);
};
```

---

### 4. Server Architecture

**Responsibility:** Multi-threaded request handling

**Threading Model:**
```
Main Thread:
  - listen() on port 8080
  - accept() connections
  - spawn new thread per client
  
Client Thread:
  while (connected):
    - recv() message
    - parse request
    - authenticate session
    - execute command
    - send() response
```

**Session Management:**
```cpp
struct Session {
    uint32_t sessionId;
    int userId;
    string username;
};

unordered_map<uint32_t, Session> sessions_;  // Thread-safe with mutex
```

**Request Handlers:**
```cpp
Message handleRegister(request, db, crypto)
Message handleLogin(request, db, crypto)
Message handleUpload(request, db, crypto)
Message handleDownload(request, db, crypto)
Message handleListFiles(request, db)
Message handleShare(request, db)
```

**Upload Flow:**
1. Validate session
2. Extract filename and file data
3. Generate random AES key + IV
4. Write plaintext to temp file
5. Encrypt temp → final storage path
6. Delete temp file
7. Store metadata in database
8. Return file ID to client

**Download Flow:**
1. Validate session
2. Check ACL (owner or has permission)
3. Retrieve file metadata from DB
4. Decrypt file to memory buffer
5. Send decrypted content to client
6. Clear memory buffer

---

### 5. Client Application

**Responsibility:** User interface and server communication

**Main Loop:**
```cpp
while (running) {
    printMenu();
    switch (userChoice) {
        case REGISTER: registerUser()
        case LOGIN: login()
        case UPLOAD: uploadFile()
        case DOWNLOAD: downloadFile()
        case LIST_FILES: listFiles()
        case SHARE: shareFile()
        case LOGOUT: logout()
    }
}
```

**Communication Pattern:**
```cpp
Message sendRequest(Message request) {
    auto data = request.serialize();
    send(socket, data);
    
    recv(socket, headerData);
    recv(socket, payloadData);
    
    return Message::deserialize(headerData + payloadData);
}
```

---

## Security Architecture

### Defense in Depth

```
┌───────────────────────────────────────────────────┐
│ Layer 1: Authentication                           │
│  - Salted password hashing (SHA-256)              │
│  - Session-based access control                   │
└───────────────────────────────────────────────────┘
┌───────────────────────────────────────────────────┐
│ Layer 2: Authorization                            │
│  - File ownership verification                    │
│  - ACL checks on every operation                  │
│  - Owner-only sharing permissions                 │
└───────────────────────────────────────────────────┘
┌───────────────────────────────────────────────────┐
│ Layer 3: Encryption (At-Rest)                     │
│  - AES-256-CBC for file content                   │
│  - Unique key + IV per file                       │
│  - Keys stored in database                        │
└───────────────────────────────────────────────────┘
┌───────────────────────────────────────────────────┐
│ Layer 4: Database Security                        │
│  - Prepared statements (SQL injection)            │
│  - Foreign key constraints                        │
│  - Transaction support                            │
└───────────────────────────────────────────────────┘
┌───────────────────────────────────────────────────┐
│ Layer 5: Memory Safety                            │
│  - RAII (no manual memory management)             │
│  - Smart pointers                                 │
│  - Vector bounds checking                         │
└───────────────────────────────────────────────────┘
```

### Threat Model

**Protected Against:**
- ✅ Unauthorized file access
- ✅ SQL injection
- ✅ Buffer overflows (C++ vectors)
- ✅ Password database compromise (hashing + salt)
- ✅ Direct file system access (encryption at-rest)

**Limitations (Future Work):**
- ⚠️ Network eavesdropping (no TLS)
- ⚠️ Session hijacking (sequential session IDs)
- ⚠️ Replay attacks (no nonce/timestamp)
- ⚠️ Key management (keys in database)
- ⚠️ Man-in-the-middle attacks

---

## Data Flow Examples

### Upload Sequence Diagram

```
Client                Server              CryptoMgr         DatabaseMgr
  |                     |                     |                   |
  |--UPLOAD(file)------>|                     |                   |
  |                     |--verify session---->|                   |
  |                     |                     |                   |
  |                     |--generateKey()----->|                   |
  |                     |<----key/IV----------|                   |
  |                     |                     |                   |
  |                     |--encryptFile()----->|                   |
  |                     |  (plaintext->disk)  |                   |
  |                     |<----encrypted-------|                   |
  |                     |                     |                   |
  |                     |--addFile(metadata)------------------>|  |
  |                     |<---fileId----------------------------|  |
  |                     |                                         |
  |<---SUCCESS(fileId)--|                                         |
```

### Download Sequence Diagram

```
Client                Server              CryptoMgr         DatabaseMgr
  |                     |                     |                   |
  |--DOWNLOAD(fileId)-->|                     |                   |
  |                     |--hasAccess(userId, fileId)--------->|   |
  |                     |<---true/false--------------------|    |
  |                     |                                        |
  |                     |--getFileById(fileId)--------------->|   |
  |                     |<---FileMetadata-------------------|    |
  |                     |  (path, key, IV)                       |
  |                     |                                        |
  |                     |--decryptFileToMemory()-->|             |
  |                     |<---plaintext buffer------|             |
  |                     |                                        |
  |<---SUCCESS(data)----|                                        |
```

### Share File Sequence Diagram

```
Client                Server                              DatabaseMgr
  |                     |                                      |
  |--SHARE(fileId,user)->|                                     |
  |                     |--isFileOwner(fileId, userId)------->|
  |                     |<---true-----------------------------|
  |                     |                                      |
  |                     |--getUserByUsername(targetUser)----->|
  |                     |<---User object---------------------|
  |                     |                                      |
  |                     |--grantPermission(fileId, targetId)->|
  |                     |<---success-------------------------|
  |                     |                                      |
  |<---SUCCESS----------|                                      |
```

---

## Performance Considerations

### Bottlenecks

1. **File Encryption/Decryption**
   - CPU-intensive operation
   - Mitigated by 4KB chunk processing
   - Parallelizable across multiple files

2. **Database Operations**
   - SQLite write lock (single writer)
   - Read operations concurrent-safe
   - Consider connection pooling

3. **Network I/O**
   - Large file transfers block thread
   - Future: async I/O or chunked transfer

### Scalability

**Current Design:**
- Thread-per-client (limited by system resources)
- ~1000-2000 concurrent connections typical

**Improvements:**
- Thread pool with async I/O
- Event-driven architecture (epoll)
- Distributed file storage
- Database clustering

---

## Deployment Architecture

```
┌─────────────────────────────────────────┐
│          Production Deployment           │
├─────────────────────────────────────────┤
│                                          │
│  ┌──────────┐         ┌──────────┐      │
│  │  Client  │◄───────►│   TLS    │      │
│  └──────────┘         │  Proxy   │      │
│                       └────┬─────┘      │
│                            │             │
│                       ┌────▼─────┐      │
│                       │  Server  │      │
│                       └────┬─────┘      │
│                            │             │
│              ┌─────────────┼────────────┐│
│              │             │            ││
│         ┌────▼───┐    ┌───▼────┐       ││
│         │SQLite  │    │ File   │       ││
│         │   DB   │    │Storage │       ││
│         └────────┘    └────────┘       ││
│                                         ││
│         (Encrypted Volume)              ││
│         └────────────────────────────────┘│
└─────────────────────────────────────────┘
```

---

## Code Organization

```
include/
  ├── CryptoManager.h      # Crypto interface
  ├── DatabaseManager.h    # DB interface
  └── Protocol.h           # Protocol definitions

src/
  ├── CryptoManager.cpp    # OpenSSL wrapper
  ├── DatabaseManager.cpp  # SQLite wrapper
  ├── Protocol.cpp         # Serialization
  ├── Server.cpp           # Server logic + main()
  └── Client.cpp           # Client UI + main()

db/
  ├── schema.sql           # Database schema
  └── secure_storage.db    # Runtime database

data/
  └── encrypted_files/     # Encrypted file storage
```

---

## Build System

```
CMakeLists.txt
  ├── Find OpenSSL
  ├── Find SQLite3
  ├── Find Threads
  ├── Compile flags (-Wall -Wextra -O3)
  ├── Build server executable
  ├── Build client executable
  └── Create data directories
```

**Compilation:**
```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

---

This architecture provides a solid foundation for a secure file storage system while maintaining clarity and extensibility for future enhancements.
