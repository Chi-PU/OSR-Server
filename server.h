#pragma once

#include <memory>

class Server {
public:
    Server();
    ~Server();
    void start();
    void stop();

private:
    // Forward declaration for PIMPL idiom (implementation hiding)
    class Impl;
    std::unique_ptr<Impl> pImpl;
};
