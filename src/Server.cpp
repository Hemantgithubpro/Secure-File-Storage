/**
 * @file Server.cpp
 * @brief Multi-threaded server with POSIX sockets
 */

#include "CryptoManager.h"
#include "DatabaseManager.h"
#include "Protocol.h"
#include <iostream>
#include <thread>
#include <mutex>
#include <unordered_map>
#include <atomic>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <fstream>
#include <filesystem>

namespace fs = std::filesystem;

// Session management
struct Session {
    uint32_t sessionId;
    int userId;
    std::string username;
};

class Server {
public:
    Server(uint16_t port, const std::string& dbPath, const std::string& dataDir)
        : port_(port), dbPath_(dbPath), dataDir_(dataDir), running_(false), nextSessionId_(1) {
        
        // Ensure data directory exists
        fs::create_directories(dataDir_);
    }

    ~Server() {
        stop();
    }

    bool start() {
        // Create socket
        serverSocket_ = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSocket_ < 0) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }

        // Set socket options
        int opt = 1;
        if (setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
            std::cerr << "Failed to set socket options" << std::endl;
            close(serverSocket_);
            return false;
        }

        // Bind socket
        struct sockaddr_in serverAddr;
        std::memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port_);

        if (bind(serverSocket_, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
            std::cerr << "Failed to bind socket" << std::endl;
            close(serverSocket_);
            return false;
        }

        // Listen
        if (listen(serverSocket_, 10) < 0) {
            std::cerr << "Failed to listen on socket" << std::endl;
            close(serverSocket_);
            return false;
        }

        running_ = true;
        std::cout << "Server started on port " << port_ << std::endl;

        // Accept connections
        while (running_) {
            struct sockaddr_in clientAddr;
            socklen_t clientLen = sizeof(clientAddr);
            
            int clientSocket = accept(serverSocket_, (struct sockaddr*)&clientAddr, &clientLen);
            if (clientSocket < 0) {
                if (running_) {
                    std::cerr << "Failed to accept connection" << std::endl;
                }
                continue;
            }

            std::cout << "New connection from " << inet_ntoa(clientAddr.sin_addr) << std::endl;

            // Handle client in a new thread
            std::thread clientThread(&Server::handleClient, this, clientSocket);
            clientThread.detach();
        }

        return true;
    }

    void stop() {
        running_ = false;
        if (serverSocket_ >= 0) {
            close(serverSocket_);
            serverSocket_ = -1;
        }
    }

private:
    uint16_t port_;
    std::string dbPath_;
    std::string dataDir_;
    int serverSocket_;
    std::atomic<bool> running_;
    std::atomic<uint32_t> nextSessionId_;
    
    std::mutex sessionsMutex_;
    std::unordered_map<uint32_t, Session> sessions_;

    // Client handler function (runs in separate thread)
    void handleClient(int clientSocket) {
        try {
            // Create database manager for this thread
            DatabaseManager db(dbPath_);
            CryptoManager crypto;

            while (running_) {
                // Read message header
                std::vector<uint8_t> headerData(Protocol::HEADER_SIZE);
                ssize_t bytesRead = recv(clientSocket, headerData.data(), Protocol::HEADER_SIZE, MSG_WAITALL);
                
                if (bytesRead <= 0) {
                    break; // Client disconnected
                }

                Protocol::MessageHeader header = Protocol::MessageHeader::deserialize(headerData);

                // Read payload
                std::vector<uint8_t> payload(header.payloadLength);
                if (header.payloadLength > 0) {
                    bytesRead = recv(clientSocket, payload.data(), header.payloadLength, MSG_WAITALL);
                    if (bytesRead <= 0) {
                        break;
                    }
                }

                // Combine header and payload
                std::vector<uint8_t> messageData;
                messageData.insert(messageData.end(), headerData.begin(), headerData.end());
                messageData.insert(messageData.end(), payload.begin(), payload.end());

                Protocol::Message request = Protocol::Message::deserialize(messageData);

                // Process request
                Protocol::Message response;
                switch (request.header.command) {
                    case Protocol::Command::REGISTER:
                        response = handleRegister(request, db, crypto);
                        break;
                    case Protocol::Command::LOGIN:
                        response = handleLogin(request, db, crypto);
                        break;
                    case Protocol::Command::UPLOAD:
                        response = handleUpload(request, db, crypto);
                        break;
                    case Protocol::Command::DOWNLOAD:
                        response = handleDownload(request, db, crypto);
                        break;
                    case Protocol::Command::LIST_FILES:
                        response = handleListFiles(request, db);
                        break;
                    case Protocol::Command::SHARE:
                        response = handleShare(request, db);
                        break;
                    case Protocol::Command::LOGOUT:
                        handleLogout(request.header.sessionId);
                        response = Protocol::createResponse(Protocol::Command::SUCCESS, 
                                                           Protocol::Status::OK, "Logged out");
                        break;
                    default:
                        response = Protocol::createResponse(Protocol::Command::ERROR,
                                                           Protocol::Status::INVALID_REQUEST,
                                                           "Unknown command");
                }

                // Send response
                auto responseData = response.serialize();
                send(clientSocket, responseData.data(), responseData.size(), 0);
            }

        } catch (const std::exception& e) {
            std::cerr << "Client handler error: " << e.what() << std::endl;
        }

        close(clientSocket);
        std::cout << "Client disconnected" << std::endl;
    }

    Protocol::Message handleRegister(const Protocol::Message& request, 
                                     DatabaseManager& db, CryptoManager& crypto) {
        auto usernameField = request.findField(Protocol::FieldType::USERNAME);
        auto passwordField = request.findField(Protocol::FieldType::PASSWORD);

        if (!usernameField || !passwordField) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_REQUEST,
                                           "Missing credentials");
        }

        std::string username = usernameField->toString();
        std::string password = passwordField->toString();

        // Generate salt and hash password
        auto salt = CryptoManager::generateSalt();
        std::string passwordHash = CryptoManager::hashPassword(password, salt);
        std::string saltHex = CryptoManager::toHex(salt);

        // Register user
        int userId = db.registerUser(username, passwordHash, saltHex);
        if (userId < 0) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::USER_EXISTS,
                                           "Username already exists");
        }

        return Protocol::createResponse(Protocol::Command::SUCCESS,
                                       Protocol::Status::OK,
                                       "Registration successful");
    }

    Protocol::Message handleLogin(const Protocol::Message& request,
                                 DatabaseManager& db, CryptoManager& crypto) {
        auto usernameField = request.findField(Protocol::FieldType::USERNAME);
        auto passwordField = request.findField(Protocol::FieldType::PASSWORD);

        if (!usernameField || !passwordField) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_REQUEST,
                                           "Missing credentials");
        }

        std::string username = usernameField->toString();
        std::string password = passwordField->toString();

        // Get user and verify password
        auto user = db.getUserByUsername(username);
        if (!user) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_CREDENTIALS,
                                           "Invalid credentials");
        }

        auto salt = CryptoManager::fromHex(user->salt);
        std::string passwordHash = CryptoManager::hashPassword(password, salt);

        if (passwordHash != user->passwordHash) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_CREDENTIALS,
                                           "Invalid credentials");
        }

        // Create session
        uint32_t sessionId = nextSessionId_++;
        {
            std::lock_guard<std::mutex> lock(sessionsMutex_);
            Session session;
            session.sessionId = sessionId;
            session.userId = user->id;
            session.username = user->username;
            sessions_[sessionId] = session;
        }

        Protocol::Message response = Protocol::createResponse(Protocol::Command::SUCCESS,
                                                              Protocol::Status::OK,
                                                              "Login successful");
        response.header.sessionId = sessionId;
        response.addField(Protocol::Field::fromInt(Protocol::FieldType::USER_ID, user->id));

        return response;
    }

    Protocol::Message handleUpload(const Protocol::Message& request,
                                  DatabaseManager& db, CryptoManager& crypto) {
        // Verify session
        auto session = getSession(request.header.sessionId);
        if (!session) {
            return Protocol::createResponse(Protocol::Command::AUTH_REQUIRED,
                                           Protocol::Status::ACCESS_DENIED,
                                           "Authentication required");
        }

        auto filenameField = request.findField(Protocol::FieldType::FILENAME);
        auto dataField = request.findField(Protocol::FieldType::FILE_DATA);

        if (!filenameField || !dataField) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_REQUEST,
                                           "Missing file data");
        }

        std::string filename = filenameField->toString();
        const auto& fileData = dataField->value;

        // Generate encryption key and IV
        auto key = CryptoManager::generateKey();
        auto iv = CryptoManager::generateIV();

        // Save file temporarily
        std::string tempPath = dataDir_ + "/temp_" + std::to_string(request.header.sessionId);
        std::ofstream tempFile(tempPath, std::ios::binary);
        tempFile.write(reinterpret_cast<const char*>(fileData.data()), fileData.size());
        tempFile.close();

        // Encrypt file
        std::string encryptedPath = dataDir_ + "/file_" + std::to_string(time(nullptr)) + "_" + filename;
        if (!crypto.encryptFile(tempPath, encryptedPath, key, iv)) {
            fs::remove(tempPath);
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INTERNAL_ERROR,
                                           "Encryption failed");
        }

        fs::remove(tempPath);

        // Add to database
        int fileId = db.addFile(filename, session->userId, encryptedPath, key, iv, fileData.size());
        if (fileId < 0) {
            fs::remove(encryptedPath);
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INTERNAL_ERROR,
                                           "Database error");
        }

        Protocol::Message response = Protocol::createResponse(Protocol::Command::SUCCESS,
                                                              Protocol::Status::OK,
                                                              "Upload successful");
        response.addField(Protocol::Field::fromInt(Protocol::FieldType::FILE_ID, fileId));

        return response;
    }

    Protocol::Message handleDownload(const Protocol::Message& request,
                                    DatabaseManager& db, CryptoManager& crypto) {
        // Verify session
        auto session = getSession(request.header.sessionId);
        if (!session) {
            return Protocol::createResponse(Protocol::Command::AUTH_REQUIRED,
                                           Protocol::Status::ACCESS_DENIED,
                                           "Authentication required");
        }

        auto fileIdField = request.findField(Protocol::FieldType::FILE_ID);
        if (!fileIdField) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_REQUEST,
                                           "Missing file ID");
        }

        uint32_t fileId = fileIdField->toInt();

        // Check access
        if (!db.hasAccess(fileId, session->userId)) {
            return Protocol::createResponse(Protocol::Command::ACCESS_DENIED,
                                           Protocol::Status::ACCESS_DENIED,
                                           "Access denied");
        }

        // Get file metadata
        auto file = db.getFileById(fileId);
        if (!file) {
            return Protocol::createResponse(Protocol::Command::NOT_FOUND,
                                           Protocol::Status::FILE_NOT_FOUND,
                                           "File not found");
        }

        // Decrypt file to memory
        auto decryptedData = crypto.decryptFileToMemory(file->filePathOnDisk, 
                                                        file->encryptionKey,
                                                        file->iv);
        if (decryptedData.empty()) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INTERNAL_ERROR,
                                           "Decryption failed");
        }

        Protocol::Message response;
        response.header.version = Protocol::VERSION;
        response.header.command = Protocol::Command::SUCCESS;
        response.header.sessionId = request.header.sessionId;
        response.addField(Protocol::Field::fromString(Protocol::FieldType::FILENAME, file->filename));
        
        Protocol::Field dataField;
        dataField.type = Protocol::FieldType::FILE_DATA;
        dataField.value = decryptedData;
        response.addField(dataField);

        return response;
    }

    Protocol::Message handleListFiles(const Protocol::Message& request, DatabaseManager& db) {
        // Verify session
        auto session = getSession(request.header.sessionId);
        if (!session) {
            return Protocol::createResponse(Protocol::Command::AUTH_REQUIRED,
                                           Protocol::Status::ACCESS_DENIED,
                                           "Authentication required");
        }

        // Get accessible files
        auto files = db.getAccessibleFiles(session->userId);

        // Build file list
        std::string fileList;
        for (const auto& file : files) {
            std::string owner = (file.ownerId == session->userId) ? "owned" : "shared";
            fileList += std::to_string(file.id) + "|" + file.filename + "|" + 
                       std::to_string(file.fileSize) + "|" + owner + "\n";
        }

        Protocol::Message response = Protocol::createResponse(Protocol::Command::SUCCESS,
                                                              Protocol::Status::OK,
                                                              "File list retrieved");
        response.addField(Protocol::Field::fromString(Protocol::FieldType::FILE_LIST, fileList));

        return response;
    }

    Protocol::Message handleShare(const Protocol::Message& request, DatabaseManager& db) {
        // Verify session
        auto session = getSession(request.header.sessionId);
        if (!session) {
            return Protocol::createResponse(Protocol::Command::AUTH_REQUIRED,
                                           Protocol::Status::ACCESS_DENIED,
                                           "Authentication required");
        }

        auto fileIdField = request.findField(Protocol::FieldType::FILE_ID);
        auto usernameField = request.findField(Protocol::FieldType::USERNAME);

        if (!fileIdField || !usernameField) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::INVALID_REQUEST,
                                           "Missing parameters");
        }

        uint32_t fileId = fileIdField->toInt();
        std::string username = usernameField->toString();

        // Get target user
        auto targetUser = db.getUserByUsername(username);
        if (!targetUser) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::FILE_NOT_FOUND,
                                           "User not found");
        }

        // Grant permission
        if (!db.grantPermission(fileId, targetUser->id, session->userId)) {
            return Protocol::createResponse(Protocol::Command::ERROR,
                                           Protocol::Status::ACCESS_DENIED,
                                           "Failed to grant permission");
        }

        return Protocol::createResponse(Protocol::Command::SUCCESS,
                                       Protocol::Status::OK,
                                       "File shared successfully");
    }

    void handleLogout(uint32_t sessionId) {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        sessions_.erase(sessionId);
    }

    Session* getSession(uint32_t sessionId) {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        auto it = sessions_.find(sessionId);
        if (it != sessions_.end()) {
            return &it->second;
        }
        return nullptr;
    }
};

int main(int argc, char* argv[]) {
    const uint16_t PORT = 8080;
    const std::string DB_PATH = "../db/secure_storage.db";
    const std::string DATA_DIR = "../data/encrypted_files";

    try {
        // Initialize database
        DatabaseManager db(DB_PATH);
        if (!db.initializeSchema()) {
            std::cerr << "Failed to initialize database" << std::endl;
            return 1;
        }

        // Start server
        Server server(PORT, DB_PATH, DATA_DIR);
        server.start();

    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
