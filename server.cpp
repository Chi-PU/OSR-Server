#include "server.h"
#include "database.h"
#include "user_auth.h"
#include "network.h"
#include "message_handler.h"
#include <thread>
#include <chrono>
#include <iostream>
#include <memory>
#include <exception>

class Server::Impl {
private:
    std::unique_ptr<OSR::Database> db_;
    std::unique_ptr<OSR::UserAuth> auth_;
    std::unique_ptr<MessageHandler> handler_;
    std::unique_ptr<NetworkServer> network_;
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

            // Initialize message handler and network server
            handler_ = std::make_unique<MessageHandler>(db_.get(), auth_.get());
            network_ = std::make_unique<NetworkServer>(9000, *handler_,
                "certs/server.crt", "certs/server.key");
            std::cout << "✓ Network server initialized on port 9000 (TLS)" << std::endl;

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
        
                        
        std::cout << "\nServer is running on port 9000..." << std::endl;
        std::cout << "Press Ctrl+C to stop" << std::endl;

        // Run the async network server (blocks until stopped)
        network_->run(2);
    }
    
    void stop() {
        if (!running_) return;
        std::cout << "\nShutting down server..." << std::endl;
        running_ = false;

        if (network_) {
            network_->get_io_context().stop();
            std::cout << "✓ Network server stopped" << std::endl;
        }

        if (db_) {
            db_->close();
            std::cout << "✓ Database connection closed" << std::endl;
        }
        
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

void Server::stop() {
    pImpl->stop();
}
