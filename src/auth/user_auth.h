#pragma once

#include "database.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <iomanip>
#include <sstream>
#include <vector>
#include <cstring>

namespace OSR {

/**
 * User authentication and security helper
 */
class UserAuth {
private:
    Database& db_;
    
    /**
     * Generate a random salt
     */
    static std::string generateSalt(size_t length = 32) {
        std::vector<unsigned char> buffer(length);
        
        if (RAND_bytes(buffer.data(), length) != 1) {
            throw std::runtime_error("Failed to generate random salt");
        }
        
        // Convert to hex string
        std::ostringstream oss;
        for (unsigned char byte : buffer) {
            oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
        }
        
        return oss.str();
    }
    
    /**
     * Hash password using SHA-256 with salt
     * Note: In production, use bcrypt or Argon2 instead!
     * This is a simplified implementation for demonstration
     */
    static std::string hashPassword(const std::string& password, const std::string& salt) {
        std::string salted = salt + password + salt; // Custom salting strategy
        
        unsigned char hash[SHA256_DIGEST_LENGTH];
        SHA256_CTX sha256;
        SHA256_Init(&sha256);
        SHA256_Update(&sha256, salted.c_str(), salted.length());
        SHA256_Final(hash, &sha256);
        
        // Convert hash to hex string
        std::ostringstream oss;
        for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
            oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
        }
        
        return oss.str();
    }
    
    /**
     * Additional PBKDF2 layer for extra security
     * Performs key derivation with multiple iterations
     */
    static std::string deriveKey(const std::string& password, 
                                  const std::string& salt,
                                  int iterations = 100000) {
        const int keyLength = 32; // 256 bits
        std::vector<unsigned char> key(keyLength);
        
        int result = PKCS5_PBKDF2_HMAC(
            password.c_str(), password.length(),
            reinterpret_cast<const unsigned char*>(salt.c_str()), salt.length(),
            iterations,
            EVP_sha256(),
            keyLength,
            key.data()
        );
        
        if (result != 1) {
            throw std::runtime_error("PBKDF2 key derivation failed");
        }
        
        // Convert to hex
        std::ostringstream oss;
        for (unsigned char byte : key) {
            oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(byte);
        }
        
        return oss.str();
    }
    
public:
    explicit UserAuth(Database& db) : db_(db) {}
    
    /**
     * Register a new user
     * Returns UserID on success, -1 on failure
     */
    int registerUser(const std::string& username, 
                     const std::string& password,
                     const std::string& country = "",
                     const std::string& server = "main") {
        
        // Validate input
        if (username.empty() || password.empty()) {
            throw std::invalid_argument("Username and password cannot be empty");
        }
        
        if (password.length() < 8) {
            throw std::invalid_argument("Password must be at least 8 characters");
        }
        
        try {
            return db_.executeTransaction([&](pqxx::work& txn) {
                // Check if username exists
                auto check = txn.exec_params(
                    "SELECT COUNT(*) FROM Users WHERE Name = $1",
                    username
                );
                
                if (check[0][0].as<int>() > 0) {
                    throw std::runtime_error("Username already exists");
                }
                
                // Generate salt
                std::string salt = generateSalt();
                
                // Hash password with custom salt
                std::string firstHash = hashPassword(password, salt);
                
                // Apply PBKDF2 for additional security
                std::string finalHash = deriveKey(firstHash, salt);
                
                // Insert user
                auto result = txn.exec_params(
                    "INSERT INTO Users (Name, Password, Salt, Country, Server) "
                    "VALUES ($1, $2, $3, $4, $5) "
                    "RETURNING UserID",
                    username, finalHash, salt, country, server
                );
                
                int userId = result[0][0].as<int>();
                
                // Initialize currency for new user
                txn.exec_params(
                    "INSERT INTO Currency (UserID, SJades, Stamina, Credits, OShards) "
                    "VALUES ($1, 0, 100, 1000, 0)",
                    userId
                );
                
                return userId;
            });
            
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Registration failed: ") + e.what());
        }
    }
    
    /**
     * Authenticate a user
     * Returns UserID on success, -1 on failure
     */
    int authenticateUser(const std::string& username, const std::string& password) {
        try {
            auto result = db_.executeQuery(
                "SELECT UserID, Password, Salt FROM Users WHERE Name = " +
                db_.getConnection().quote(username)
            );
            
            if (result.empty()) {
                return -1; // User not found
            }
            
            int userId = result[0]["UserID"].as<int>();
            std::string storedHash = result[0]["Password"].as<std::string>();
            std::string salt = result[0]["Salt"].as<std::string>();
            
            // Hash provided password with same salt
            std::string firstHash = hashPassword(password, salt);
            std::string computedHash = deriveKey(firstHash, salt);
            
            // Constant-time comparison to prevent timing attacks
            if (computedHash.length() != storedHash.length()) {
                return -1;
            }
            
            bool match = true;
            for (size_t i = 0; i < computedHash.length(); i++) {
                if (computedHash[i] != storedHash[i]) {
                    match = false;
                }
            }
            
            if (!match) {
                return -1; // Invalid password
            }
            
            // Log successful login
            db_.executeQuery(
                "INSERT INTO AuditLog (UserID, Action, TableName, IPAddress) "
                "VALUES (" + std::to_string(userId) + ", 'LOGIN', 'Users', NULL)"
            );
            
            return userId;
            
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Authentication failed: ") + e.what());
        }
    }
    
    /**
     * Change user password
     */
    bool changePassword(int userId, 
                       const std::string& oldPassword,
                       const std::string& newPassword) {
        
        if (newPassword.length() < 8) {
            throw std::invalid_argument("New password must be at least 8 characters");
        }
        
        try {
            return db_.executeTransaction([&](pqxx::work& txn) {
                // Verify old password
                auto result = txn.exec_params(
                    "SELECT Password, Salt FROM Users WHERE UserID = $1",
                    userId
                );
                
                if (result.empty()) {
                    return false;
                }
                
                std::string storedHash = result[0]["Password"].as<std::string>();
                std::string salt = result[0]["Salt"].as<std::string>();
                
                std::string oldHash = deriveKey(hashPassword(oldPassword, salt), salt);
                
                if (oldHash != storedHash) {
                    return false; // Old password incorrect
                }
                
                // Generate new salt for new password
                std::string newSalt = generateSalt();
                std::string newHash = deriveKey(hashPassword(newPassword, newSalt), newSalt);
                
                // Update password
                txn.exec_params(
                    "UPDATE Users SET Password = $1, Salt = $2 WHERE UserID = $3",
                    newHash, newSalt, userId
                );
                
                return true;
            });
            
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Password change failed: ") + e.what());
        }
    }
    
    /**
     * Get user info (without sensitive data)
     */
    struct UserInfo {
        int userId;
        std::string name;
        std::string country;
        std::string server;
        std::string createTime;
    };
    
    UserInfo getUserInfo(int userId) {
        auto result = db_.executeQuery(
            "SELECT UserID, Name, Country, Server, CreateTime "
            "FROM Users WHERE UserID = " + std::to_string(userId)
        );
        
        if (result.empty()) {
            throw std::runtime_error("User not found");
        }
        
        UserInfo info;
        info.userId = result[0]["UserID"].as<int>();
        info.name = result[0]["Name"].as<std::string>();
        info.country = result[0]["Country"].as<std::string>("");
        info.server = result[0]["Server"].as<std::string>("");
        info.createTime = result[0]["CreateTime"].as<std::string>();
        
        return info;
    }
};

} // namespace OSR
