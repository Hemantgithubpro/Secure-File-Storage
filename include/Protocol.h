/**
 * @file Protocol.h
 * @brief Network protocol definitions for client-server communication
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <cstdint>
#include <string>
#include <vector>

namespace Protocol {

// Protocol version
constexpr uint8_t VERSION = 1;

// Command codes
enum class Command : uint8_t {
    REGISTER = 0x01,
    LOGIN = 0x02,
    UPLOAD = 0x03,
    DOWNLOAD = 0x04,
    LIST_FILES = 0x05,
    SHARE = 0x06,
    REVOKE = 0x07,
    DELETE = 0x08,
    LOGOUT = 0x09,
    
    // Response codes
    SUCCESS = 0x80,
    ERROR = 0x81,
    AUTH_REQUIRED = 0x82,
    ACCESS_DENIED = 0x83,
    NOT_FOUND = 0x84
};

// Status codes
enum class Status : uint8_t {
    OK = 0x00,
    INVALID_CREDENTIALS = 0x01,
    USER_EXISTS = 0x02,
    FILE_NOT_FOUND = 0x03,
    ACCESS_DENIED = 0x04,
    INTERNAL_ERROR = 0x05,
    INVALID_REQUEST = 0x06
};

/**
 * Protocol Message Format:
 * 
 * [ Header (9 bytes) ][ Payload (variable) ]
 * 
 * Header:
 * - Version (1 byte): Protocol version
 * - Command (1 byte): Command/Response code
 * - Session ID (4 bytes): User session identifier
 * - Payload Length (4 bytes): Length of payload in bytes
 * 
 * Payload:
 * - Command-specific data (TLV format: Type-Length-Value)
 */

constexpr size_t HEADER_SIZE = 9;
constexpr size_t MAX_PAYLOAD_SIZE = 100 * 1024 * 1024; // 100 MB max

// Header structure
struct MessageHeader {
    uint8_t version;
    Command command;
    uint32_t sessionId;
    uint32_t payloadLength;
    
    // Serialize header to bytes
    std::vector<uint8_t> serialize() const;
    
    // Deserialize header from bytes
    static MessageHeader deserialize(const std::vector<uint8_t>& data);
};

// TLV (Type-Length-Value) field types
enum class FieldType : uint8_t {
    USERNAME = 0x01,
    PASSWORD = 0x02,
    FILENAME = 0x03,
    FILE_DATA = 0x04,
    FILE_ID = 0x05,
    USER_ID = 0x06,
    STATUS = 0x07,
    MESSAGE = 0x08,
    FILE_LIST = 0x09,
    FILE_SIZE = 0x0A
};

// TLV field
struct Field {
    FieldType type;
    std::vector<uint8_t> value;
    
    // Serialize field to bytes
    std::vector<uint8_t> serialize() const;
    
    // Deserialize field from bytes
    static Field deserialize(const uint8_t* data, size_t& offset);
    
    // Helper: Create field from string
    static Field fromString(FieldType type, const std::string& str);
    
    // Helper: Create field from integer
    static Field fromInt(FieldType type, uint32_t val);
    
    // Helper: Get string from field
    std::string toString() const;
    
    // Helper: Get integer from field
    uint32_t toInt() const;
};

// Message structure
struct Message {
    MessageHeader header;
    std::vector<Field> fields;
    
    // Serialize entire message
    std::vector<uint8_t> serialize() const;
    
    // Deserialize message from bytes
    static Message deserialize(const std::vector<uint8_t>& data);
    
    // Helper: Find field by type
    Field* findField(FieldType type);
    const Field* findField(FieldType type) const;
    
    // Helper: Add field
    void addField(const Field& field);
};

// Helper functions for creating messages
Message createRegisterRequest(const std::string& username, const std::string& password);
Message createLoginRequest(const std::string& username, const std::string& password);
Message createUploadRequest(uint32_t sessionId, const std::string& filename, 
                           const std::vector<uint8_t>& fileData);
Message createDownloadRequest(uint32_t sessionId, uint32_t fileId);
Message createListFilesRequest(uint32_t sessionId);
Message createShareRequest(uint32_t sessionId, uint32_t fileId, const std::string& username);
Message createResponse(Command responseCode, Status status, const std::string& message = "");

} // namespace Protocol

#endif // PROTOCOL_H
