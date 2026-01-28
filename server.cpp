#include "server.h"
#include "database.h"
#include "user_auth.h"
#include <thread>
#include <chrono>
#include <iostream>
#include <memory>
#include <exception>

class Server::Impl {
private:
    std::unique_ptr<OSR::Database> db_;
    std::unique_ptr<OSR::UserAuth> auth_;
    bool running_;
    
public:
    Impl() : running_(false) {}
    
    void initialize() {
        try {
            std::cout << "Initializing OSR Game Server..." << std::endl;
            
            // Initialize database connection
            std::cout << "Connecting to database..." << std::endl;
            db_ = std::make_unique<OSR::Database>("db_config.ini");
            
            if (!db_->isConnected()) {
                throw std::runtime_error("Failed to connect to database");
            }
            
            std::cout << "✓ Database connected" << std::endl;
            
            // Initialize authentication system
            auth_ = std::make_unique<OSR::UserAuth>(*db_);
            std::cout << "✓ Authentication system initialized" << std::endl;
            
            // Test database query
            auto result = db_->executeQuery("SELECT COUNT(*) as user_count FROM Users");
            int userCount = result[0]["user_count"].as<int>();
            std::cout << "✓ Database operational (" << userCount << " users registered)" << std::endl;
            
        } catch (const std::exception& e) {
            std::cerr << "✗ Initialization failed: " << e.what() << std::endl;
            throw;
        }
    }
    
    void start() {
        if (!db_ || !db_->isConnected()) {
            throw std::runtime_error("Database not initialized. Call initialize() first.");
        }
        
        running_ = true;
        std::cout << "\n==================================" << std::endl;
        std::cout << "OSR Game Server Started" << std::endl;
        std::cout << "==================================" << std::endl;
        
        // Example: Demonstrate user registration and login
        demonstrateAuth();
        
        std::cout << "\nServer is running..." << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;
        
        // Main server loop would go here
        // This is where you'd handle client connections, game logic, etc.
        while (running_) {
            // Handle client requests
            // Process game events
            // Update game state
            
            // For now, just a placeholder
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
    
    void stop() {
        std::cout << "\nShutting down server..." << std::endl;
        running_ = false;
        
        if (db_) {
            db_->close();
            std::cout << "✓ Database connection closed" << std::endl;
        }
        
        std::cout << "✓ Server stopped" << std::endl;
    }
    
    void demonstrateAuth() {
        std::cout << "\n--- Authentication Demo ---" << std::endl;
        
        try {
            // Try to register a test user
            std::string testUser = "test_player_" + std::to_string(time(nullptr));
            std::string testPass = "SecurePass123!";
            
            std::cout << "Registering user: " << testUser << std::endl;
            int userId = auth_->registerUser(testUser, testPass, "US", "main");
            std::cout << "✓ User registered with ID: " << userId << std::endl;
            
            // Try to login
            std::cout << "Attempting login..." << std::endl;
            int authId = auth_->authenticateUser(testUser, testPass);
            
            if (authId == userId) {
                std::cout << "✓ Login successful!" << std::endl;
                
                // Get user info
                auto userInfo = auth_->getUserInfo(authId);
                std::cout << "  Name: " << userInfo.name << std::endl;
                std::cout << "  Country: " << userInfo.country << std::endl;
                std::cout << "  Server: " << userInfo.server << std::endl;
                std::cout << "  Created: " << userInfo.createTime << std::endl;
            } else {
                std::cout << "✗ Login failed" << std::endl;
            }
            
            // Try wrong password
            std::cout << "Testing wrong password..." << std::endl;
            int wrongAuth = auth_->authenticateUser(testUser, "WrongPassword");
            if (wrongAuth == -1) {
                std::cout << "✓ Wrong password correctly rejected" << std::endl;
            }
            
        } catch (const std::exception& e) {
            std::cerr << "Demo error: " << e.what() << std::endl;
        }
        
        std::cout << "--- End Demo ---\n" << std::endl;
    }
    
    OSR::Database* getDatabase() {
        return db_.get();
    }
    
    OSR::UserAuth* getAuth() {
        return auth_.get();
    }
};

// Server implementation
Server::Server() : pImpl(std::make_unique<Impl>()) {
    pImpl->initialize();
}

Server::~Server() {
    if (pImpl) {
        pImpl->stop();
    }
}

void Server::start() {
    pImpl->start();
}
