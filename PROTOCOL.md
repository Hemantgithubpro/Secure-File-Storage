# Protocol Specification

## Secure File Storage System - Communication Protocol v1.0

### Overview

This document describes the binary network protocol used for client-server communication in the Secure File Storage System.

## Message Structure

All messages follow a standardized format with a fixed-size header and variable-length payload.

### Complete Message Format

```
┌──────────────────────────────────────────────────────────┐
│                    MESSAGE HEADER (9 bytes)               │
├──────────────────────────────────────────────────────────┤
│                    PAYLOAD (variable)                     │
└──────────────────────────────────────────────────────────┘
```

### Header Structure (9 bytes)

```
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|   Version     |   Command     |          Session ID           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|   Session ID  |                Payload Length                 |
| (continued)   |                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
| Payload Len   |
| (continued)   |
+-+-+-+-+-+-+-+-+
```

**Fields:**
- **Version** (1 byte): Protocol version (currently 0x01)
- **Command** (1 byte): Command or response code
- **Session ID** (4 bytes, network byte order): Unique session identifier
- **Payload Length** (4 bytes, network byte order): Length of payload in bytes

### Payload Structure (TLV Format)

The payload consists of zero or more Type-Length-Value (TLV) fields:

```
┌────────────────────────────────────────┐
│  Type (1 byte)                         │
├────────────────────────────────────────┤
│  Length (4 bytes, network byte order)  │
├────────────────────────────────────────┤
│  Value (variable length)               │
└────────────────────────────────────────┘
```

Multiple TLV fields are concatenated in sequence.

## Command Codes

### Client Requests

| Command | Code | Description |
|---------|------|-------------|
| REGISTER | 0x01 | Register a new user |
| LOGIN | 0x02 | Authenticate user |
| UPLOAD | 0x03 | Upload a file |
| DOWNLOAD | 0x04 | Download a file |
| LIST_FILES | 0x05 | List accessible files |
| SHARE | 0x06 | Share file with another user |
| REVOKE | 0x07 | Revoke file access |
| DELETE | 0x08 | Delete a file |
| LOGOUT | 0x09 | End session |

### Server Responses

| Response | Code | Description |
|----------|------|-------------|
| SUCCESS | 0x80 | Operation completed successfully |
| ERROR | 0x81 | General error occurred |
| AUTH_REQUIRED | 0x82 | Authentication required |
| ACCESS_DENIED | 0x83 | Permission denied |
| NOT_FOUND | 0x84 | Requested resource not found |

## Field Types

| Field Type | Code | Data Type | Description |
|-----------|------|-----------|-------------|
| USERNAME | 0x01 | String | User's username |
| PASSWORD | 0x02 | String | User's password |
| FILENAME | 0x03 | String | File name |
| FILE_DATA | 0x04 | Binary | File content |
| FILE_ID | 0x05 | uint32_t | File identifier |
| USER_ID | 0x06 | uint32_t | User identifier |
| STATUS | 0x07 | uint32_t | Status code |
| MESSAGE | 0x08 | String | Text message |
| FILE_LIST | 0x09 | String | Formatted file list |
| FILE_SIZE | 0x0A | uint32_t | File size in bytes |

## Status Codes

| Status | Code | Description |
|--------|------|-------------|
| OK | 0x00 | Success |
| INVALID_CREDENTIALS | 0x01 | Wrong username/password |
| USER_EXISTS | 0x02 | Username already taken |
| FILE_NOT_FOUND | 0x03 | File does not exist |
| ACCESS_DENIED | 0x04 | No permission |
| INTERNAL_ERROR | 0x05 | Server error |
| INVALID_REQUEST | 0x06 | Malformed request |

## Message Examples

### 1. REGISTER Request

**Purpose:** Create a new user account

**Request:**
```
Header:
  Version: 0x01
  Command: 0x01 (REGISTER)
  Session ID: 0x00000000
  Payload Length: [calculated]

Payload:
  Field 1 - USERNAME:
    Type: 0x01
    Length: 0x00000005
    Value: "alice"
  
  Field 2 - PASSWORD:
    Type: 0x02
    Length: 0x0000000D
    Value: "SecurePass123"
```

**Response (Success):**
```
Header:
  Version: 0x01
  Command: 0x80 (SUCCESS)
  Session ID: 0x00000000
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000000 (OK)
  
  Field 2 - MESSAGE:
    Type: 0x08
    Length: 0x00000017
    Value: "Registration successful"
```

**Response (Error - User Exists):**
```
Header:
  Version: 0x01
  Command: 0x81 (ERROR)
  Session ID: 0x00000000
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000002 (USER_EXISTS)
  
  Field 2 - MESSAGE:
    Type: 0x08
    Length: 0x00000019
    Value: "Username already exists"
```

### 2. LOGIN Request

**Purpose:** Authenticate and create session

**Request:**
```
Header:
  Version: 0x01
  Command: 0x02 (LOGIN)
  Session ID: 0x00000000
  Payload Length: [calculated]

Payload:
  Field 1 - USERNAME:
    Type: 0x01
    Length: 0x00000005
    Value: "alice"
  
  Field 2 - PASSWORD:
    Type: 0x02
    Length: 0x0000000D
    Value: "SecurePass123"
```

**Response (Success):**
```
Header:
  Version: 0x01
  Command: 0x80 (SUCCESS)
  Session ID: 0x00000001 (newly created)
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000000 (OK)
  
  Field 2 - USER_ID:
    Type: 0x06
    Length: 0x00000004
    Value: 0x00000001
  
  Field 3 - MESSAGE:
    Type: 0x08
    Length: 0x00000011
    Value: "Login successful"
```

### 3. UPLOAD Request

**Purpose:** Upload a file for secure storage

**Request:**
```
Header:
  Version: 0x01
  Command: 0x03 (UPLOAD)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - FILENAME:
    Type: 0x03
    Length: 0x0000000C
    Value: "document.pdf"
  
  Field 2 - FILE_DATA:
    Type: 0x04
    Length: 0x00200000 (2MB example)
    Value: [binary file content]
```

**Response (Success):**
```
Header:
  Version: 0x01
  Command: 0x80 (SUCCESS)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000000 (OK)
  
  Field 2 - FILE_ID:
    Type: 0x05
    Length: 0x00000004
    Value: 0x00000001
  
  Field 3 - MESSAGE:
    Type: 0x08
    Length: 0x00000012
    Value: "Upload successful"
```

### 4. DOWNLOAD Request

**Purpose:** Download and decrypt a file

**Request:**
```
Header:
  Version: 0x01
  Command: 0x04 (DOWNLOAD)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - FILE_ID:
    Type: 0x05
    Length: 0x00000004
    Value: 0x00000001
```

**Response (Success):**
```
Header:
  Version: 0x01
  Command: 0x80 (SUCCESS)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - FILENAME:
    Type: 0x03
    Length: 0x0000000C
    Value: "document.pdf"
  
  Field 2 - FILE_DATA:
    Type: 0x04
    Length: 0x00200000
    Value: [decrypted file content]
```

**Response (Error - Access Denied):**
```
Header:
  Version: 0x01
  Command: 0x83 (ACCESS_DENIED)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000004 (ACCESS_DENIED)
  
  Field 2 - MESSAGE:
    Type: 0x08
    Length: 0x0000000E
    Value: "Access denied"
```

### 5. LIST_FILES Request

**Purpose:** Get list of accessible files

**Request:**
```
Header:
  Version: 0x01
  Command: 0x05 (LIST_FILES)
  Session ID: 0x00000001
  Payload Length: 0x00000000 (no payload)
```

**Response (Success):**
```
Header:
  Version: 0x01
  Command: 0x80 (SUCCESS)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000000 (OK)
  
  Field 2 - FILE_LIST:
    Type: 0x09
    Length: [calculated]
    Value: "1|document.pdf|2048576|owned\n2|report.docx|1024000|shared\n"
```

**File List Format:**
```
<file_id>|<filename>|<size>|<ownership>\n
```

### 6. SHARE Request

**Purpose:** Grant file access to another user

**Request:**
```
Header:
  Version: 0x01
  Command: 0x06 (SHARE)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - FILE_ID:
    Type: 0x05
    Length: 0x00000004
    Value: 0x00000001
  
  Field 2 - USERNAME:
    Type: 0x01
    Length: 0x00000003
    Value: "bob"
```

**Response (Success):**
```
Header:
  Version: 0x01
  Command: 0x80 (SUCCESS)
  Session ID: 0x00000001
  Payload Length: [calculated]

Payload:
  Field 1 - STATUS:
    Type: 0x07
    Length: 0x00000004
    Value: 0x00000000 (OK)
  
  Field 2 - MESSAGE:
    Type: 0x08
    Length: 0x0000001A
    Value: "File shared successfully"
```

## Security Considerations

### 1. No Encryption at Transport Layer
- Current implementation uses plaintext TCP
- **Recommendation:** Implement TLS/SSL for production

### 2. Session Management
- Session IDs are sequential (predictable)
- **Recommendation:** Use cryptographically random session tokens

### 3. Authentication
- Password sent in plaintext over network
- **Recommendation:** Use challenge-response or TLS

### 4. Message Integrity
- No HMAC or digital signatures
- **Recommendation:** Add message authentication codes

### 5. Replay Attack Prevention
- No nonce or timestamp mechanism
- **Recommendation:** Include timestamp and sequence numbers

## Implementation Notes

### Byte Order
- All multi-byte integers use **network byte order** (big-endian)
- Use `htonl()` and `ntohl()` for conversion

### Maximum Sizes
- Maximum payload size: 100 MB (configurable)
- Maximum field size: Limited by uint32_t length field

### Error Handling
- Clients should handle connection drops gracefully
- Servers should validate all field types and lengths
- Invalid messages should result in ERROR response

### Timeout Recommendations
- Connection timeout: 30 seconds
- Read timeout: 60 seconds
- Idle session timeout: 15 minutes

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | 2025-11-24 | Initial protocol specification |

---

**Note:** This protocol is designed for educational purposes. Production systems should implement additional security layers including TLS/SSL, authentication tokens, and message integrity verification.
