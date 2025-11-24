/**
 * @file CryptoManager.cpp
 * @brief Implementation of cryptographic operations
 */

#include "CryptoManager.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cstring>

CryptoManager::CryptoManager() {
    // Initialize OpenSSL
    OpenSSL_add_all_algorithms();
    ERR_load_crypto_strings();
}

CryptoManager::~CryptoManager() {
    // Cleanup OpenSSL
    EVP_cleanup();
    ERR_free_strings();
}

void CryptoManager::handleErrors() {
    ERR_print_errors_fp(stderr);
    throw std::runtime_error("OpenSSL error occurred");
}

bool CryptoManager::encryptFile(const std::string& inputPath,
                                const std::string& outputPath,
                                const std::vector<unsigned char>& key,
                                const std::vector<unsigned char>& iv) {
    if (key.size() != AES_KEY_SIZE || iv.size() != AES_IV_SIZE) {
        std::cerr << "Invalid key or IV size" << std::endl;
        return false;
    }

    std::ifstream inFile(inputPath, std::ios::binary);
    if (!inFile) {
        std::cerr << "Cannot open input file: " << inputPath << std::endl;
        return false;
    }

    std::ofstream outFile(outputPath, std::ios::binary);
    if (!outFile) {
        std::cerr << "Cannot open output file: " << outputPath << std::endl;
        return false;
    }

    try {
        // Create and initialize context
        std::unique_ptr<EVP_CIPHER_CTX, EVPCipherContextDeleter> ctx(EVP_CIPHER_CTX_new());
        if (!ctx) handleErrors();

        // Initialize encryption operation
        if (1 != EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, key.data(), iv.data())) {
            handleErrors();
        }

        // Buffer for reading/writing
        constexpr size_t BUFFER_SIZE = 4096;
        unsigned char inBuffer[BUFFER_SIZE];
        unsigned char outBuffer[BUFFER_SIZE + EVP_CIPHER_block_size(EVP_aes_256_cbc())];
        int outLen;

        // Encrypt file in chunks
        while (inFile.read(reinterpret_cast<char*>(inBuffer), BUFFER_SIZE) || inFile.gcount() > 0) {
            int bytesRead = inFile.gcount();
            
            if (1 != EVP_EncryptUpdate(ctx.get(), outBuffer, &outLen, inBuffer, bytesRead)) {
                handleErrors();
            }
            
            outFile.write(reinterpret_cast<char*>(outBuffer), outLen);
        }

        // Finalize encryption
        if (1 != EVP_EncryptFinal_ex(ctx.get(), outBuffer, &outLen)) {
            handleErrors();
        }
        outFile.write(reinterpret_cast<char*>(outBuffer), outLen);

        return true;

    } catch (const std::exception& e) {
        std::cerr << "Encryption error: " << e.what() << std::endl;
        return false;
    }
}

bool CryptoManager::decryptFile(const std::string& inputPath,
                                const std::string& outputPath,
                                const std::vector<unsigned char>& key,
                                const std::vector<unsigned char>& iv) {
    if (key.size() != AES_KEY_SIZE || iv.size() != AES_IV_SIZE) {
        std::cerr << "Invalid key or IV size" << std::endl;
        return false;
    }

    std::ifstream inFile(inputPath, std::ios::binary);
    if (!inFile) {
        std::cerr << "Cannot open input file: " << inputPath << std::endl;
        return false;
    }

    std::ofstream outFile(outputPath, std::ios::binary);
    if (!outFile) {
        std::cerr << "Cannot open output file: " << outputPath << std::endl;
        return false;
    }

    try {
        // Create and initialize context
        std::unique_ptr<EVP_CIPHER_CTX, EVPCipherContextDeleter> ctx(EVP_CIPHER_CTX_new());
        if (!ctx) handleErrors();

        // Initialize decryption operation
        if (1 != EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, key.data(), iv.data())) {
            handleErrors();
        }

        // Buffer for reading/writing
        constexpr size_t BUFFER_SIZE = 4096;
        unsigned char inBuffer[BUFFER_SIZE];
        unsigned char outBuffer[BUFFER_SIZE + EVP_CIPHER_block_size(EVP_aes_256_cbc())];
        int outLen;

        // Decrypt file in chunks
        while (inFile.read(reinterpret_cast<char*>(inBuffer), BUFFER_SIZE) || inFile.gcount() > 0) {
            int bytesRead = inFile.gcount();
            
            if (1 != EVP_DecryptUpdate(ctx.get(), outBuffer, &outLen, inBuffer, bytesRead)) {
                handleErrors();
            }
            
            outFile.write(reinterpret_cast<char*>(outBuffer), outLen);
        }

        // Finalize decryption
        if (1 != EVP_DecryptFinal_ex(ctx.get(), outBuffer, &outLen)) {
            handleErrors();
        }
        outFile.write(reinterpret_cast<char*>(outBuffer), outLen);

        return true;

    } catch (const std::exception& e) {
        std::cerr << "Decryption error: " << e.what() << std::endl;
        return false;
    }
}

std::vector<unsigned char> CryptoManager::decryptFileToMemory(
    const std::string& inputPath,
    const std::vector<unsigned char>& key,
    const std::vector<unsigned char>& iv) {
    
    std::vector<unsigned char> result;
    
    if (key.size() != AES_KEY_SIZE || iv.size() != AES_IV_SIZE) {
        std::cerr << "Invalid key or IV size" << std::endl;
        return result;
    }

    std::ifstream inFile(inputPath, std::ios::binary);
    if (!inFile) {
        std::cerr << "Cannot open input file: " << inputPath << std::endl;
        return result;
    }

    try {
        // Create and initialize context
        std::unique_ptr<EVP_CIPHER_CTX, EVPCipherContextDeleter> ctx(EVP_CIPHER_CTX_new());
        if (!ctx) handleErrors();

        // Initialize decryption operation
        if (1 != EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, key.data(), iv.data())) {
            handleErrors();
        }

        constexpr size_t BUFFER_SIZE = 4096;
        unsigned char inBuffer[BUFFER_SIZE];
        unsigned char outBuffer[BUFFER_SIZE + EVP_CIPHER_block_size(EVP_aes_256_cbc())];
        int outLen;

        // Decrypt file in chunks
        while (inFile.read(reinterpret_cast<char*>(inBuffer), BUFFER_SIZE) || inFile.gcount() > 0) {
            int bytesRead = inFile.gcount();
            
            if (1 != EVP_DecryptUpdate(ctx.get(), outBuffer, &outLen, inBuffer, bytesRead)) {
                handleErrors();
            }
            
            result.insert(result.end(), outBuffer, outBuffer + outLen);
        }

        // Finalize decryption
        if (1 != EVP_DecryptFinal_ex(ctx.get(), outBuffer, &outLen)) {
            handleErrors();
        }
        result.insert(result.end(), outBuffer, outBuffer + outLen);

        return result;

    } catch (const std::exception& e) {
        std::cerr << "Decryption to memory error: " << e.what() << std::endl;
        return std::vector<unsigned char>();
    }
}

std::vector<unsigned char> CryptoManager::generateKey() {
    std::vector<unsigned char> key(AES_KEY_SIZE);
    if (RAND_bytes(key.data(), AES_KEY_SIZE) != 1) {
        throw std::runtime_error("Failed to generate random key");
    }
    return key;
}

std::vector<unsigned char> CryptoManager::generateIV() {
    std::vector<unsigned char> iv(AES_IV_SIZE);
    if (RAND_bytes(iv.data(), AES_IV_SIZE) != 1) {
        throw std::runtime_error("Failed to generate random IV");
    }
    return iv;
}

std::vector<unsigned char> CryptoManager::generateSalt() {
    std::vector<unsigned char> salt(SALT_SIZE);
    if (RAND_bytes(salt.data(), SALT_SIZE) != 1) {
        throw std::runtime_error("Failed to generate random salt");
    }
    return salt;
}

std::string CryptoManager::hashPassword(const std::string& password,
                                       const std::vector<unsigned char>& salt) {
    // Combine password and salt
    std::vector<unsigned char> combined;
    combined.insert(combined.end(), password.begin(), password.end());
    combined.insert(combined.end(), salt.begin(), salt.end());

    // Compute SHA-256 hash
    unsigned char hash[SHA256_SIZE];
    SHA256(combined.data(), combined.size(), hash);

    // Convert to hex string
    return toHex(std::vector<unsigned char>(hash, hash + SHA256_SIZE));
}

std::string CryptoManager::toHex(const std::vector<unsigned char>& data) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (unsigned char byte : data) {
        oss << std::setw(2) << static_cast<int>(byte);
    }
    return oss.str();
}

std::vector<unsigned char> CryptoManager::fromHex(const std::string& hex) {
    std::vector<unsigned char> data;
    for (size_t i = 0; i < hex.length(); i += 2) {
        std::string byteString = hex.substr(i, 2);
        unsigned char byte = static_cast<unsigned char>(std::stoi(byteString, nullptr, 16));
        data.push_back(byte);
    }
    return data;
}
