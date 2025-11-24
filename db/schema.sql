-- ===================================================================
-- Secure File Storage and Sharing System - Database Schema
-- SQLite Database Schema
-- ===================================================================

-- Users Table: Stores user credentials with salted hashed passwords
CREATE TABLE IF NOT EXISTS users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    username TEXT UNIQUE NOT NULL,
    password_hash TEXT NOT NULL,  -- SHA-256 hash of (password + salt)
    salt TEXT NOT NULL,            -- Random salt for password hashing
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Files Table: Stores metadata about encrypted files
CREATE TABLE IF NOT EXISTS files (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    filename TEXT NOT NULL,
    owner_id INTEGER NOT NULL,
    file_path_on_disk TEXT NOT NULL,  -- Path to encrypted file
    encryption_key BLOB NOT NULL,      -- AES-256 key (encrypted or stored securely)
    iv BLOB NOT NULL,                  -- Initialization Vector for AES-256
    file_size INTEGER NOT NULL,        -- Original file size
    uploaded_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (owner_id) REFERENCES users(id) ON DELETE CASCADE
);

-- Permissions Table: Access Control List (ACL)
CREATE TABLE IF NOT EXISTS permissions (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    file_id INTEGER NOT NULL,
    user_id INTEGER NOT NULL,
    permission_type TEXT DEFAULT 'read',  -- 'read', 'write' (future extension)
    granted_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (file_id) REFERENCES files(id) ON DELETE CASCADE,
    FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
    UNIQUE(file_id, user_id)  -- Prevent duplicate permissions
);

-- Index for faster permission lookups
CREATE INDEX IF NOT EXISTS idx_permissions_file_user ON permissions(file_id, user_id);
CREATE INDEX IF NOT EXISTS idx_files_owner ON files(owner_id);
CREATE INDEX IF NOT EXISTS idx_users_username ON users(username);
