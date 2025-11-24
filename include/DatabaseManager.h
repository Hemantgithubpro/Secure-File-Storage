/**
 * @file DatabaseManager.h
 * @brief SQLite database manager for user authentication and ACL
 */

#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <sqlite3.h>

struct User {
    int id;
    std::string username;
    std::string passwordHash;
    std::string salt;
};

struct FileMetadata {
    int id;
    std::string filename;
    int ownerId;
    std::string filePathOnDisk;
    std::vector<unsigned char> encryptionKey;
    std::vector<unsigned char> iv;
    long fileSize;
};

class DatabaseManager {
public:
    /**
     * @brief Constructs DatabaseManager and opens/creates database
     * @param dbPath Path to SQLite database file
     */
    explicit DatabaseManager(const std::string& dbPath);
    
    /**
     * @brief Destructor - closes database connection
     */
    ~DatabaseManager();

    // Disable copy/move
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    /**
     * @brief Initializes database schema (creates tables if they don't exist)
     * @return true if successful
     */
    bool initializeSchema();

    // ==================== User Management ====================
    
    /**
     * @brief Registers a new user with hashed password
     * @param username Unique username
     * @param passwordHash SHA-256 hash of password+salt
     * @param salt Random salt used for hashing
     * @return User ID if successful, -1 otherwise
     */
    int registerUser(const std::string& username,
                    const std::string& passwordHash,
                    const std::string& salt);

    /**
     * @brief Authenticates user login
     * @param username Username
     * @param passwordHash Hash to verify
     * @return User object if authenticated, std::nullopt otherwise
     */
    std::optional<User> authenticateUser(const std::string& username,
                                        const std::string& passwordHash);

    /**
     * @brief Gets user by ID
     * @param userId User ID
     * @return User object if found, std::nullopt otherwise
     */
    std::optional<User> getUserById(int userId);

    /**
     * @brief Gets user by username
     * @param username Username
     * @return User object if found, std::nullopt otherwise
     */
    std::optional<User> getUserByUsername(const std::string& username);

    // ==================== File Management ====================
    
    /**
     * @brief Adds file metadata to database
     * @param filename Original filename
     * @param ownerId Owner's user ID
     * @param filePathOnDisk Path to encrypted file on disk
     * @param encryptionKey AES-256 key
     * @param iv Initialization vector
     * @param fileSize Original file size
     * @return File ID if successful, -1 otherwise
     */
    int addFile(const std::string& filename,
               int ownerId,
               const std::string& filePathOnDisk,
               const std::vector<unsigned char>& encryptionKey,
               const std::vector<unsigned char>& iv,
               long fileSize);

    /**
     * @brief Gets file metadata by ID
     * @param fileId File ID
     * @return FileMetadata if found, std::nullopt otherwise
     */
    std::optional<FileMetadata> getFileById(int fileId);

    /**
     * @brief Gets all files owned by a user
     * @param userId Owner's user ID
     * @return Vector of FileMetadata
     */
    std::vector<FileMetadata> getFilesByOwner(int userId);

    /**
     * @brief Gets all files accessible to a user (owned + shared)
     * @param userId User ID
     * @return Vector of FileMetadata
     */
    std::vector<FileMetadata> getAccessibleFiles(int userId);

    /**
     * @brief Deletes file metadata
     * @param fileId File ID
     * @return true if successful
     */
    bool deleteFile(int fileId);

    // ==================== Access Control (ACL) ====================
    
    /**
     * @brief Grants read permission to a user for a file
     * @param fileId File ID
     * @param userId User ID to grant access to
     * @param ownerId Owner's user ID (for authorization check)
     * @return true if successful
     */
    bool grantPermission(int fileId, int userId, int ownerId);

    /**
     * @brief Revokes read permission from a user
     * @param fileId File ID
     * @param userId User ID to revoke access from
     * @param ownerId Owner's user ID (for authorization check)
     * @return true if successful
     */
    bool revokePermission(int fileId, int userId, int ownerId);

    /**
     * @brief Checks if user has access to a file
     * @param fileId File ID
     * @param userId User ID
     * @return true if user owns the file or has been granted permission
     */
    bool hasAccess(int fileId, int userId);

    /**
     * @brief Gets list of users who have access to a file
     * @param fileId File ID
     * @return Vector of usernames
     */
    std::vector<std::string> getFileAccessList(int fileId);

private:
    sqlite3* db_;
    std::string dbPath_;

    /**
     * @brief Executes a SQL statement
     * @param sql SQL query
     * @return true if successful
     */
    bool executeSQL(const std::string& sql);

    /**
     * @brief Checks if user is the owner of a file
     */
    bool isFileOwner(int fileId, int userId);
};

#endif // DATABASE_MANAGER_H
