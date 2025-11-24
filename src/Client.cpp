/**
 * @file Client.cpp
 * @brief Client application for secure file storage system
 */

#include "Protocol.h"
#include "CryptoManager.h"
#include <iostream>
#include <fstream>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <filesystem>

namespace fs = std::filesystem;

class Client {
public:
    Client(const std::string& serverIp, uint16_t serverPort)
        : serverIp_(serverIp), serverPort_(serverPort), socket_(-1), sessionId_(0) {}

    ~Client() {
        disconnect();
    }

    bool connect() {
        socket_ = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_ < 0) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }

        struct sockaddr_in serverAddr;
        std::memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort_);

        if (inet_pton(AF_INET, serverIp_.c_str(), &serverAddr.sin_addr) <= 0) {
            std::cerr << "Invalid address" << std::endl;
            close(socket_);
            return false;
        }

        if (::connect(socket_, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
            std::cerr << "Connection failed" << std::endl;
            close(socket_);
            return false;
        }

        std::cout << "Connected to server" << std::endl;
        return true;
    }

    void disconnect() {
        if (socket_ >= 0) {
            if (sessionId_ != 0) {
                logout();
            }
            close(socket_);
            socket_ = -1;
        }
    }

    bool registerUser(const std::string& username, const std::string& password) {
        Protocol::Message request = Protocol::createRegisterRequest(username, password);
        Protocol::Message response = sendRequest(request);

        if (response.header.command == Protocol::Command::SUCCESS) {
            std::cout << "Registration successful!" << std::endl;
            return true;
        } else {
            auto msgField = response.findField(Protocol::FieldType::MESSAGE);
            if (msgField) {
                std::cout << "Registration failed: " << msgField->toString() << std::endl;
            }
            return false;
        }
    }

    bool login(const std::string& username, const std::string& password) {
        Protocol::Message request = Protocol::createLoginRequest(username, password);
        Protocol::Message response = sendRequest(request);

        if (response.header.command == Protocol::Command::SUCCESS) {
            sessionId_ = response.header.sessionId;
            auto userIdField = response.findField(Protocol::FieldType::USER_ID);
            if (userIdField) {
                userId_ = userIdField->toInt();
            }
            std::cout << "Login successful! Session ID: " << sessionId_ << std::endl;
            return true;
        } else {
            auto msgField = response.findField(Protocol::FieldType::MESSAGE);
            if (msgField) {
                std::cout << "Login failed: " << msgField->toString() << std::endl;
            }
            return false;
        }
    }

    void logout() {
        Protocol::Message request;
        request.header.version = Protocol::VERSION;
        request.header.command = Protocol::Command::LOGOUT;
        request.header.sessionId = sessionId_;

        sendRequest(request);
        sessionId_ = 0;
        std::cout << "Logged out" << std::endl;
    }

    bool uploadFile(const std::string& filePath) {
        if (sessionId_ == 0) {
            std::cout << "Not logged in" << std::endl;
            return false;
        }

        // Read file
        std::ifstream file(filePath, std::ios::binary);
        if (!file) {
            std::cout << "Cannot open file: " << filePath << std::endl;
            return false;
        }

        std::vector<uint8_t> fileData((std::istreambuf_iterator<char>(file)),
                                      std::istreambuf_iterator<char>());
        file.close();

        // Get filename
        fs::path path(filePath);
        std::string filename = path.filename().string();

        // Create upload request
        Protocol::Message request = Protocol::createUploadRequest(sessionId_, filename, fileData);
        Protocol::Message response = sendRequest(request);

        if (response.header.command == Protocol::Command::SUCCESS) {
            auto fileIdField = response.findField(Protocol::FieldType::FILE_ID);
            if (fileIdField) {
                std::cout << "Upload successful! File ID: " << fileIdField->toInt() << std::endl;
            }
            return true;
        } else {
            auto msgField = response.findField(Protocol::FieldType::MESSAGE);
            if (msgField) {
                std::cout << "Upload failed: " << msgField->toString() << std::endl;
            }
            return false;
        }
    }

    bool downloadFile(uint32_t fileId, const std::string& outputPath) {
        if (sessionId_ == 0) {
            std::cout << "Not logged in" << std::endl;
            return false;
        }

        Protocol::Message request = Protocol::createDownloadRequest(sessionId_, fileId);
        Protocol::Message response = sendRequest(request);

        if (response.header.command == Protocol::Command::SUCCESS) {
            auto filenameField = response.findField(Protocol::FieldType::FILENAME);
            auto dataField = response.findField(Protocol::FieldType::FILE_DATA);

            if (filenameField && dataField) {
                std::string filename = filenameField->toString();
                const auto& data = dataField->value;

                std::string savePath = outputPath.empty() ? filename : outputPath;
                
                std::ofstream outFile(savePath, std::ios::binary);
                outFile.write(reinterpret_cast<const char*>(data.data()), data.size());
                outFile.close();

                std::cout << "Download successful! Saved to: " << savePath << std::endl;
                return true;
            }
        } else {
            auto msgField = response.findField(Protocol::FieldType::MESSAGE);
            if (msgField) {
                std::cout << "Download failed: " << msgField->toString() << std::endl;
            }
        }
        return false;
    }

    void listFiles() {
        if (sessionId_ == 0) {
            std::cout << "Not logged in" << std::endl;
            return;
        }

        Protocol::Message request = Protocol::createListFilesRequest(sessionId_);
        Protocol::Message response = sendRequest(request);

        if (response.header.command == Protocol::Command::SUCCESS) {
            auto listField = response.findField(Protocol::FieldType::FILE_LIST);
            if (listField) {
                std::string fileList = listField->toString();
                
                std::cout << "\n=== Your Files ===" << std::endl;
                std::cout << "ID\tFilename\t\tSize\t\tOwnership" << std::endl;
                std::cout << "-----------------------------------------------------------" << std::endl;
                
                if (fileList.empty()) {
                    std::cout << "No files available" << std::endl;
                } else {
                    std::cout << fileList;
                }
            }
        } else {
            auto msgField = response.findField(Protocol::FieldType::MESSAGE);
            if (msgField) {
                std::cout << "Failed to list files: " << msgField->toString() << std::endl;
            }
        }
    }

    bool shareFile(uint32_t fileId, const std::string& username) {
        if (sessionId_ == 0) {
            std::cout << "Not logged in" << std::endl;
            return false;
        }

        Protocol::Message request = Protocol::createShareRequest(sessionId_, fileId, username);
        Protocol::Message response = sendRequest(request);

        if (response.header.command == Protocol::Command::SUCCESS) {
            std::cout << "File shared successfully with " << username << std::endl;
            return true;
        } else {
            auto msgField = response.findField(Protocol::FieldType::MESSAGE);
            if (msgField) {
                std::cout << "Share failed: " << msgField->toString() << std::endl;
            }
            return false;
        }
    }

private:
    std::string serverIp_;
    uint16_t serverPort_;
    int socket_;
    uint32_t sessionId_;
    uint32_t userId_;

    Protocol::Message sendRequest(const Protocol::Message& request) {
        auto requestData = request.serialize();

        // Send request
        ssize_t bytesSent = send(socket_, requestData.data(), requestData.size(), 0);
        if (bytesSent < 0) {
            std::cerr << "Failed to send request" << std::endl;
            return Protocol::Message();
        }

        // Read response header
        std::vector<uint8_t> headerData(Protocol::HEADER_SIZE);
        ssize_t bytesRead = recv(socket_, headerData.data(), Protocol::HEADER_SIZE, MSG_WAITALL);
        if (bytesRead <= 0) {
            std::cerr << "Failed to receive response" << std::endl;
            return Protocol::Message();
        }

        Protocol::MessageHeader header = Protocol::MessageHeader::deserialize(headerData);

        // Read payload
        std::vector<uint8_t> payload(header.payloadLength);
        if (header.payloadLength > 0) {
            bytesRead = recv(socket_, payload.data(), header.payloadLength, MSG_WAITALL);
            if (bytesRead <= 0) {
                std::cerr << "Failed to receive payload" << std::endl;
                return Protocol::Message();
            }
        }

        // Combine and deserialize
        std::vector<uint8_t> responseData;
        responseData.insert(responseData.end(), headerData.begin(), headerData.end());
        responseData.insert(responseData.end(), payload.begin(), payload.end());

        return Protocol::Message::deserialize(responseData);
    }
};

void printMenu() {
    std::cout << "\n=== Secure File Storage Client ===" << std::endl;
    std::cout << "1. Register" << std::endl;
    std::cout << "2. Login" << std::endl;
    std::cout << "3. Upload File" << std::endl;
    std::cout << "4. Download File" << std::endl;
    std::cout << "5. List Files" << std::endl;
    std::cout << "6. Share File" << std::endl;
    std::cout << "7. Logout" << std::endl;
    std::cout << "8. Exit" << std::endl;
    std::cout << "Choose an option: ";
}

int main(int argc, char* argv[]) {
    const std::string SERVER_IP = "127.0.0.1";
    const uint16_t SERVER_PORT = 8080;

    Client client(SERVER_IP, SERVER_PORT);

    if (!client.connect()) {
        return 1;
    }

    bool running = true;
    while (running) {
        printMenu();
        
        int choice;
        std::cin >> choice;
        std::cin.ignore(); // Clear newline

        switch (choice) {
            case 1: {
                std::string username, password;
                std::cout << "Username: ";
                std::getline(std::cin, username);
                std::cout << "Password: ";
                std::getline(std::cin, password);
                client.registerUser(username, password);
                break;
            }
            case 2: {
                std::string username, password;
                std::cout << "Username: ";
                std::getline(std::cin, username);
                std::cout << "Password: ";
                std::getline(std::cin, password);
                client.login(username, password);
                break;
            }
            case 3: {
                std::string filePath;
                std::cout << "File path: ";
                std::getline(std::cin, filePath);
                client.uploadFile(filePath);
                break;
            }
            case 4: {
                uint32_t fileId;
                std::string outputPath;
                std::cout << "File ID: ";
                std::cin >> fileId;
                std::cin.ignore();
                std::cout << "Output path (leave empty for original name): ";
                std::getline(std::cin, outputPath);
                client.downloadFile(fileId, outputPath);
                break;
            }
            case 5: {
                client.listFiles();
                break;
            }
            case 6: {
                uint32_t fileId;
                std::string username;
                std::cout << "File ID: ";
                std::cin >> fileId;
                std::cin.ignore();
                std::cout << "Share with username: ";
                std::getline(std::cin, username);
                client.shareFile(fileId, username);
                break;
            }
            case 7: {
                client.logout();
                break;
            }
            case 8: {
                running = false;
                break;
            }
            default:
                std::cout << "Invalid option" << std::endl;
        }
    }

    return 0;
}
