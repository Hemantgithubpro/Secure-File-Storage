/**
 * @file Protocol.cpp
 * @brief Implementation of network protocol
 */

#include "Protocol.h"
#include <cstring>
#include <arpa/inet.h>

namespace Protocol {

// ==================== MessageHeader ====================

std::vector<uint8_t> MessageHeader::serialize() const {
    std::vector<uint8_t> data(HEADER_SIZE);
    data[0] = version;
    data[1] = static_cast<uint8_t>(command);
    
    uint32_t sid = htonl(sessionId);
    std::memcpy(&data[2], &sid, 4);
    
    uint32_t len = htonl(payloadLength);
    std::memcpy(&data[6], &len, 4);
    
    return data;
}

MessageHeader MessageHeader::deserialize(const std::vector<uint8_t>& data) {
    MessageHeader header;
    header.version = data[0];
    header.command = static_cast<Command>(data[1]);
    
    uint32_t sid;
    std::memcpy(&sid, &data[2], 4);
    header.sessionId = ntohl(sid);
    
    uint32_t len;
    std::memcpy(&len, &data[6], 4);
    header.payloadLength = ntohl(len);
    
    return header;
}

// ==================== Field ====================

std::vector<uint8_t> Field::serialize() const {
    std::vector<uint8_t> data;
    
    // Type (1 byte)
    data.push_back(static_cast<uint8_t>(type));
    
    // Length (4 bytes)
    uint32_t len = htonl(static_cast<uint32_t>(value.size()));
    uint8_t lenBytes[4];
    std::memcpy(lenBytes, &len, 4);
    data.insert(data.end(), lenBytes, lenBytes + 4);
    
    // Value
    data.insert(data.end(), value.begin(), value.end());
    
    return data;
}

Field Field::deserialize(const uint8_t* data, size_t& offset) {
    Field field;
    
    // Type
    field.type = static_cast<FieldType>(data[offset]);
    offset += 1;
    
    // Length
    uint32_t len;
    std::memcpy(&len, &data[offset], 4);
    len = ntohl(len);
    offset += 4;
    
    // Value
    field.value.assign(data + offset, data + offset + len);
    offset += len;
    
    return field;
}

Field Field::fromString(FieldType type, const std::string& str) {
    Field field;
    field.type = type;
    field.value.assign(str.begin(), str.end());
    return field;
}

Field Field::fromInt(FieldType type, uint32_t val) {
    Field field;
    field.type = type;
    uint32_t netVal = htonl(val);
    field.value.resize(4);
    std::memcpy(field.value.data(), &netVal, 4);
    return field;
}

std::string Field::toString() const {
    return std::string(value.begin(), value.end());
}

uint32_t Field::toInt() const {
    if (value.size() != 4) return 0;
    uint32_t val;
    std::memcpy(&val, value.data(), 4);
    return ntohl(val);
}

// ==================== Message ====================

std::vector<uint8_t> Message::serialize() const {
    // Serialize payload first
    std::vector<uint8_t> payload;
    for (const auto& field : fields) {
        auto fieldData = field.serialize();
        payload.insert(payload.end(), fieldData.begin(), fieldData.end());
    }
    
    // Update header with payload length
    MessageHeader updatedHeader = header;
    updatedHeader.payloadLength = static_cast<uint32_t>(payload.size());
    
    // Serialize header
    auto headerData = updatedHeader.serialize();
    
    // Combine header and payload
    std::vector<uint8_t> message;
    message.insert(message.end(), headerData.begin(), headerData.end());
    message.insert(message.end(), payload.begin(), payload.end());
    
    return message;
}

Message Message::deserialize(const std::vector<uint8_t>& data) {
    Message message;
    
    // Deserialize header
    std::vector<uint8_t> headerData(data.begin(), data.begin() + HEADER_SIZE);
    message.header = MessageHeader::deserialize(headerData);
    
    // Deserialize fields
    size_t offset = HEADER_SIZE;
    while (offset < data.size()) {
        Field field = Field::deserialize(data.data(), offset);
        message.fields.push_back(field);
    }
    
    return message;
}

Field* Message::findField(FieldType type) {
    for (auto& field : fields) {
        if (field.type == type) {
            return &field;
        }
    }
    return nullptr;
}

const Field* Message::findField(FieldType type) const {
    for (const auto& field : fields) {
        if (field.type == type) {
            return &field;
        }
    }
    return nullptr;
}

void Message::addField(const Field& field) {
    fields.push_back(field);
}

// ==================== Helper Functions ====================

Message createRegisterRequest(const std::string& username, const std::string& password) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = Command::REGISTER;
    msg.header.sessionId = 0;
    msg.addField(Field::fromString(FieldType::USERNAME, username));
    msg.addField(Field::fromString(FieldType::PASSWORD, password));
    return msg;
}

Message createLoginRequest(const std::string& username, const std::string& password) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = Command::LOGIN;
    msg.header.sessionId = 0;
    msg.addField(Field::fromString(FieldType::USERNAME, username));
    msg.addField(Field::fromString(FieldType::PASSWORD, password));
    return msg;
}

Message createUploadRequest(uint32_t sessionId, const std::string& filename,
                           const std::vector<uint8_t>& fileData) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = Command::UPLOAD;
    msg.header.sessionId = sessionId;
    msg.addField(Field::fromString(FieldType::FILENAME, filename));
    
    Field dataField;
    dataField.type = FieldType::FILE_DATA;
    dataField.value = fileData;
    msg.addField(dataField);
    
    return msg;
}

Message createDownloadRequest(uint32_t sessionId, uint32_t fileId) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = Command::DOWNLOAD;
    msg.header.sessionId = sessionId;
    msg.addField(Field::fromInt(FieldType::FILE_ID, fileId));
    return msg;
}

Message createListFilesRequest(uint32_t sessionId) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = Command::LIST_FILES;
    msg.header.sessionId = sessionId;
    return msg;
}

Message createShareRequest(uint32_t sessionId, uint32_t fileId, const std::string& username) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = Command::SHARE;
    msg.header.sessionId = sessionId;
    msg.addField(Field::fromInt(FieldType::FILE_ID, fileId));
    msg.addField(Field::fromString(FieldType::USERNAME, username));
    return msg;
}

Message createResponse(Command responseCode, Status status, const std::string& message) {
    Message msg;
    msg.header.version = VERSION;
    msg.header.command = responseCode;
    msg.header.sessionId = 0;
    msg.addField(Field::fromInt(FieldType::STATUS, static_cast<uint32_t>(status)));
    if (!message.empty()) {
        msg.addField(Field::fromString(FieldType::MESSAGE, message));
    }
    return msg;
}

} // namespace Protocol
