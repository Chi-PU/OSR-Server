#include "server.h"
#include <iostream>
#include <csignal>
#include <memory>

// Global server instance for signal handling
std::unique_ptr<Server> g_server;

// Signal handler for graceful shutdown
void signalHandler(int signal) {
    std::cout << "\nReceived signal " << signal << ", shutting down..." << std::endl;
    // Server destructor will handle cleanup
    exit(0);
}

int main(int argc, char* argv[]) {
    // Suppress unused parameter warnings
    (void)argc;
    (void)argv;
    
    try {
        std::cout << "=========================================" << std::endl;
        std::cout << "OSR Game Server" << std::endl;
        std::cout << "=========================================" << std::endl;
        std::cout << std::endl;

        // Set up signal handlers for graceful shutdown
        signal(SIGINT, signalHandler);   // Ctrl+C
        signal(SIGTERM, signalHandler);  // Termination signal

        // Create and start server
        g_server = std::make_unique<Server>();
        g_server->start();

        return 0;

    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "Unknown fatal error occurred" << std::endl;
        return 1;
    }
}
