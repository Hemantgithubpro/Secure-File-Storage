/**
 * @file DatabaseManager.cpp
 * @brief Implementation of SQLite database operations
 */

#include "DatabaseManager.h"
#include "CryptoManager.h"
#include <iostream>
#include <fstream>
#include <sstream>

DatabaseManager::DatabaseManager(const std::string& dbPath) 
    : db_(nullptr), dbPath_(dbPath) {
    
    int rc = sqlite3_open(dbPath.c_str(), &db_);
    if (rc != SQLITE_OK) {
        std::cerr << "Cannot open database: " << sqlite3_errmsg(db_) << std::endl;
        db_ = nullptr;
        throw std::runtime_error("Failed to open database");
    }
    
    // Enable foreign keys
    executeSQL("PRAGMA foreign_keys = ON;");
}

DatabaseManager::~DatabaseManager() {
    if (db_) {
        sqlite3_close(db_);
    }
}

bool DatabaseManager::executeSQL(const std::string& sql) {
    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}

bool DatabaseManager::initializeSchema() {
    std::ifstream schemaFile("../db/schema.sql");
    if (!schemaFile) {
        std::cerr << "Cannot open schema.sql file" << std::endl;
        return false;
    }

    std::stringstream buffer;
    buffer << schemaFile.rdbuf();
    std::string schema = buffer.str();

    return executeSQL(schema);
}

// ==================== User Management ====================

int DatabaseManager::registerUser(const std::string& username,
                                  const std::string& passwordHash,
                                  const std::string& salt) {
    sqlite3_stmt* stmt;
    const char* sql = "INSERT INTO users (username, password_hash, salt) VALUES (?, ?, ?);";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db_) << std::endl;
        return -1;
    }

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, passwordHash.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, salt.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        std::cerr << "Failed to register user: " << sqlite3_errmsg(db_) << std::endl;
        return -1;
    }

    return static_cast<int>(sqlite3_last_insert_rowid(db_));
}

std::optional<User> DatabaseManager::authenticateUser(const std::string& username,
                                                      const std::string& passwordHash) {
    sqlite3_stmt* stmt;
    const char* sql = "SELECT id, username, password_hash, salt FROM users WHERE username = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db_) << std::endl;
        return std::nullopt;
    }

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        User user;
        user.id = sqlite3_column_int(stmt, 0);
        user.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        user.passwordHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        user.salt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));

        sqlite3_finalize(stmt);

        // Verify password hash
        if (user.passwordHash == passwordHash) {
            return user;
        }
    }

    sqlite3_finalize(stmt);
    return std::nullopt;
}

std::optional<User> DatabaseManager::getUserById(int userId) {
    sqlite3_stmt* stmt;
    const char* sql = "SELECT id, username, password_hash, salt FROM users WHERE id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return std::nullopt;
    }

    sqlite3_bind_int(stmt, 1, userId);

    rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        User user;
        user.id = sqlite3_column_int(stmt, 0);
        user.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        user.passwordHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        user.salt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));

        sqlite3_finalize(stmt);
        return user;
    }

    sqlite3_finalize(stmt);
    return std::nullopt;
}

std::optional<User> DatabaseManager::getUserByUsername(const std::string& username) {
    sqlite3_stmt* stmt;
    const char* sql = "SELECT id, username, password_hash, salt FROM users WHERE username = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return std::nullopt;
    }

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        User user;
        user.id = sqlite3_column_int(stmt, 0);
        user.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        user.passwordHash = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        user.salt = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));

        sqlite3_finalize(stmt);
        return user;
    }

    sqlite3_finalize(stmt);
    return std::nullopt;
}

// ==================== File Management ====================

int DatabaseManager::addFile(const std::string& filename,
                             int ownerId,
                             const std::string& filePathOnDisk,
                             const std::vector<unsigned char>& encryptionKey,
                             const std::vector<unsigned char>& iv,
                             long fileSize) {
    sqlite3_stmt* stmt;
    const char* sql = "INSERT INTO files (filename, owner_id, file_path_on_disk, "
                     "encryption_key, iv, file_size) VALUES (?, ?, ?, ?, ?, ?);";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << "Failed to prepare statement: " << sqlite3_errmsg(db_) << std::endl;
        return -1;
    }

    sqlite3_bind_text(stmt, 1, filename.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, ownerId);
    sqlite3_bind_text(stmt, 3, filePathOnDisk.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt, 4, encryptionKey.data(), encryptionKey.size(), SQLITE_TRANSIENT);
    sqlite3_bind_blob(stmt, 5, iv.data(), iv.size(), SQLITE_TRANSIENT);
    sqlite3_bind_int64(stmt, 6, fileSize);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        std::cerr << "Failed to add file: " << sqlite3_errmsg(db_) << std::endl;
        return -1;
    }

    return static_cast<int>(sqlite3_last_insert_rowid(db_));
}

std::optional<FileMetadata> DatabaseManager::getFileById(int fileId) {
    sqlite3_stmt* stmt;
    const char* sql = "SELECT id, filename, owner_id, file_path_on_disk, "
                     "encryption_key, iv, file_size FROM files WHERE id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return std::nullopt;
    }

    sqlite3_bind_int(stmt, 1, fileId);

    rc = sqlite3_step(stmt);
    if (rc == SQLITE_ROW) {
        FileMetadata file;
        file.id = sqlite3_column_int(stmt, 0);
        file.filename = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        file.ownerId = sqlite3_column_int(stmt, 2);
        file.filePathOnDisk = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        
        const unsigned char* keyBlob = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 4));
        int keySize = sqlite3_column_bytes(stmt, 4);
        file.encryptionKey = std::vector<unsigned char>(keyBlob, keyBlob + keySize);
        
        const unsigned char* ivBlob = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 5));
        int ivSize = sqlite3_column_bytes(stmt, 5);
        file.iv = std::vector<unsigned char>(ivBlob, ivBlob + ivSize);
        
        file.fileSize = sqlite3_column_int64(stmt, 6);

        sqlite3_finalize(stmt);
        return file;
    }

    sqlite3_finalize(stmt);
    return std::nullopt;
}

std::vector<FileMetadata> DatabaseManager::getFilesByOwner(int userId) {
    std::vector<FileMetadata> files;
    sqlite3_stmt* stmt;
    const char* sql = "SELECT id, filename, owner_id, file_path_on_disk, "
                     "encryption_key, iv, file_size FROM files WHERE owner_id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return files;
    }

    sqlite3_bind_int(stmt, 1, userId);

    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        FileMetadata file;
        file.id = sqlite3_column_int(stmt, 0);
        file.filename = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        file.ownerId = sqlite3_column_int(stmt, 2);
        file.filePathOnDisk = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        
        const unsigned char* keyBlob = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 4));
        int keySize = sqlite3_column_bytes(stmt, 4);
        file.encryptionKey = std::vector<unsigned char>(keyBlob, keyBlob + keySize);
        
        const unsigned char* ivBlob = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 5));
        int ivSize = sqlite3_column_bytes(stmt, 5);
        file.iv = std::vector<unsigned char>(ivBlob, ivBlob + ivSize);
        
        file.fileSize = sqlite3_column_int64(stmt, 6);

        files.push_back(file);
    }

    sqlite3_finalize(stmt);
    return files;
}

std::vector<FileMetadata> DatabaseManager::getAccessibleFiles(int userId) {
    std::vector<FileMetadata> files;
    sqlite3_stmt* stmt;
    const char* sql = "SELECT DISTINCT f.id, f.filename, f.owner_id, f.file_path_on_disk, "
                     "f.encryption_key, f.iv, f.file_size FROM files f "
                     "LEFT JOIN permissions p ON f.id = p.file_id "
                     "WHERE f.owner_id = ? OR p.user_id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return files;
    }

    sqlite3_bind_int(stmt, 1, userId);
    sqlite3_bind_int(stmt, 2, userId);

    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        FileMetadata file;
        file.id = sqlite3_column_int(stmt, 0);
        file.filename = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        file.ownerId = sqlite3_column_int(stmt, 2);
        file.filePathOnDisk = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        
        const unsigned char* keyBlob = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 4));
        int keySize = sqlite3_column_bytes(stmt, 4);
        file.encryptionKey = std::vector<unsigned char>(keyBlob, keyBlob + keySize);
        
        const unsigned char* ivBlob = static_cast<const unsigned char*>(sqlite3_column_blob(stmt, 5));
        int ivSize = sqlite3_column_bytes(stmt, 5);
        file.iv = std::vector<unsigned char>(ivBlob, ivBlob + ivSize);
        
        file.fileSize = sqlite3_column_int64(stmt, 6);

        files.push_back(file);
    }

    sqlite3_finalize(stmt);
    return files;
}

bool DatabaseManager::deleteFile(int fileId) {
    sqlite3_stmt* stmt;
    const char* sql = "DELETE FROM files WHERE id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, fileId);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return (rc == SQLITE_DONE);
}

// ==================== Access Control (ACL) ====================

bool DatabaseManager::grantPermission(int fileId, int userId, int ownerId) {
    // Verify ownership
    if (!isFileOwner(fileId, ownerId)) {
        std::cerr << "User is not the owner of the file" << std::endl;
        return false;
    }

    sqlite3_stmt* stmt;
    const char* sql = "INSERT OR IGNORE INTO permissions (file_id, user_id) VALUES (?, ?);";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, fileId);
    sqlite3_bind_int(stmt, 2, userId);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return (rc == SQLITE_DONE);
}

bool DatabaseManager::revokePermission(int fileId, int userId, int ownerId) {
    // Verify ownership
    if (!isFileOwner(fileId, ownerId)) {
        std::cerr << "User is not the owner of the file" << std::endl;
        return false;
    }

    sqlite3_stmt* stmt;
    const char* sql = "DELETE FROM permissions WHERE file_id = ? AND user_id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, fileId);
    sqlite3_bind_int(stmt, 2, userId);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    return (rc == SQLITE_DONE);
}

bool DatabaseManager::hasAccess(int fileId, int userId) {
    // Check if user is the owner
    auto file = getFileById(fileId);
    if (!file) return false;
    if (file->ownerId == userId) return true;

    // Check if user has permission
    sqlite3_stmt* stmt;
    const char* sql = "SELECT COUNT(*) FROM permissions WHERE file_id = ? AND user_id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return false;
    }

    sqlite3_bind_int(stmt, 1, fileId);
    sqlite3_bind_int(stmt, 2, userId);

    rc = sqlite3_step(stmt);
    int count = 0;
    if (rc == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }

    sqlite3_finalize(stmt);
    return count > 0;
}

std::vector<std::string> DatabaseManager::getFileAccessList(int fileId) {
    std::vector<std::string> usernames;
    
    sqlite3_stmt* stmt;
    const char* sql = "SELECT u.username FROM users u "
                     "JOIN permissions p ON u.id = p.user_id "
                     "WHERE p.file_id = ?;";
    
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return usernames;
    }

    sqlite3_bind_int(stmt, 1, fileId);

    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        std::string username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
        usernames.push_back(username);
    }

    sqlite3_finalize(stmt);
    return usernames;
}

bool DatabaseManager::isFileOwner(int fileId, int userId) {
    auto file = getFileById(fileId);
    if (!file) return false;
    return file->ownerId == userId;
}
