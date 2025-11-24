/**
 * @file CryptoManager.h
 * @brief Cryptographic operations manager using OpenSSL EVP API
 * 
 * Provides secure encryption/decryption (AES-256-CBC) and password hashing (SHA-256)
 */

#ifndef CRYPTO_MANAGER_H
#define CRYPTO_MANAGER_H

#include <string>
#include <vector>
#include <memory>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <openssl/err.h>

class CryptoManager {
public:
    static constexpr size_t AES_KEY_SIZE = 32;  // AES-256
    static constexpr size_t AES_IV_SIZE = 16;   // 128-bit IV
    static constexpr size_t SALT_SIZE = 16;     // 128-bit salt
    static constexpr size_t SHA256_SIZE = 32;   // SHA-256 hash size

    CryptoManager();
    ~CryptoManager();

    // Disable copy/move to prevent key leakage
    CryptoManager(const CryptoManager&) = delete;
    CryptoManager& operator=(const CryptoManager&) = delete;

    /**
     * @brief Encrypts a file using AES-256-CBC
     * @param inputPath Path to plaintext file
     * @param outputPath Path to save encrypted file
     * @param key 32-byte AES key
     * @param iv 16-byte initialization vector
     * @return true if successful, false otherwise
     */
    bool encryptFile(const std::string& inputPath, 
                     const std::string& outputPath,
                     const std::vector<unsigned char>& key,
                     const std::vector<unsigned char>& iv);

    /**
     * @brief Decrypts a file using AES-256-CBC
     * @param inputPath Path to encrypted file
     * @param outputPath Path to save decrypted file
     * @param key 32-byte AES key
     * @param iv 16-byte initialization vector
     * @return true if successful, false otherwise
     */
    bool decryptFile(const std::string& inputPath,
                     const std::string& outputPath,
                     const std::vector<unsigned char>& key,
                     const std::vector<unsigned char>& iv);

    /**
     * @brief Decrypts file into memory buffer
     * @param inputPath Path to encrypted file
     * @param key 32-byte AES key
     * @param iv 16-byte initialization vector
     * @return Decrypted data or empty vector on failure
     */
    std::vector<unsigned char> decryptFileToMemory(
        const std::string& inputPath,
        const std::vector<unsigned char>& key,
        const std::vector<unsigned char>& iv);

    /**
     * @brief Generates a random AES-256 key
     * @return 32-byte random key
     */
    static std::vector<unsigned char> generateKey();

    /**
     * @brief Generates a random initialization vector
     * @return 16-byte random IV
     */
    static std::vector<unsigned char> generateIV();

    /**
     * @brief Generates a random salt for password hashing
     * @return 16-byte random salt
     */
    static std::vector<unsigned char> generateSalt();

    /**
     * @brief Computes SHA-256 hash of (password + salt)
     * @param password User password
     * @param salt Random salt
     * @return SHA-256 hash as hex string
     */
    static std::string hashPassword(const std::string& password,
                                    const std::vector<unsigned char>& salt);

    /**
     * @brief Converts binary data to hex string
     */
    static std::string toHex(const std::vector<unsigned char>& data);

    /**
     * @brief Converts hex string to binary data
     */
    static std::vector<unsigned char> fromHex(const std::string& hex);

private:
    void handleErrors();
    
    // OpenSSL context holders (using RAII)
    struct EVPCipherContextDeleter {
        void operator()(EVP_CIPHER_CTX* ctx) const {
            if (ctx) EVP_CIPHER_CTX_free(ctx);
        }
    };
    
    struct EVPMDContextDeleter {
        void operator()(EVP_MD_CTX* ctx) const {
            if (ctx) EVP_MD_CTX_free(ctx);
        }
    };
};

#endif // CRYPTO_MANAGER_H
