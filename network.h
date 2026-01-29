#pragma once

#include <asio.hpp>
#include <memory>
#include <vector>
#include <thread>
#include <iostream>
#include <cstdint>
#include <functional>
#include "osr_messages.pb.h"
#include "message_handler.h"

using asio::ip::tcp;

class Session : public std::enable_shared_from_this<Session> {
private:
    tcp::socket socket_;
    MessageHandler& handler_;
    uint8_t header_buf_[4];
    std::vector<uint8_t> body_buf_;

public:
    Session(tcp::socket socket, MessageHandler& handler)
        : socket_(std::move(socket)), handler_(handler) {}

    void start() {
        std::cout << "[Session] Client connected: "
                  << socket_.remote_endpoint() << std::endl;
        async_read_header();
    }

private:
    void async_read_header() {
        auto self = shared_from_this();
        asio::async_read(socket_, asio::buffer(header_buf_, 4),
            [this, self](std::error_code ec, std::size_t /*length*/) {
                if (ec) {
                    if (ec != asio::error::eof) {
                        std::cerr << "[Session] Header read error: "
                                  << ec.message() << std::endl;
                    }
                    std::cout << "[Session] Client disconnected" << std::endl;
                    return;
                }
                uint32_t body_len = (static_cast<uint32_t>(header_buf_[0]) << 24)
                                  | (static_cast<uint32_t>(header_buf_[1]) << 16)
                                  | (static_cast<uint32_t>(header_buf_[2]) << 8)
                                  | (static_cast<uint32_t>(header_buf_[3]));

                if (body_len == 0 || body_len > 1024 * 1024) {
                    std::cerr << "[Session] Invalid message length: "
                              << body_len << std::endl;
                    return;
                }
                body_buf_.resize(body_len);
                async_read_body(body_len);
            });
    }

    void async_read_body(uint32_t body_len) {
        auto self = shared_from_this();
        asio::async_read(socket_, asio::buffer(body_buf_.data(), body_len),
            [this, self](std::error_code ec, std::size_t /*length*/) {
                if (ec) {
                    std::cerr << "[Session] Body read error: "
                              << ec.message() << std::endl;
                    return;
                }
                handle_message();
                async_read_header();
            });
    }

    void handle_message() {
        osr::ClientMessage msg;
        if (!msg.ParseFromArray(body_buf_.data(), static_cast<int>(body_buf_.size()))) {
            std::cerr << "[Session] Failed to parse ClientMessage" << std::endl;
            osr::ServerResponse err_resp;
            err_resp.set_success(false);
            err_resp.set_message("Failed to parse message");
            send_response(err_resp);
            return;
        }

        osr::ServerResponse resp;
        switch (msg.type()) {
            case osr::LOGIN:
                resp = handler_.handleLogin(msg.login());
                break;
            case osr::GACHA_PULL:
                resp = handler_.handleGachaPull(msg.gacha_pull());
                break;
            case osr::GAME_ACTION:
                resp = handler_.handleGameAction(msg.game_action());
                break;
            default:
                resp.set_success(false);
                resp.set_message("Unknown message type");
                break;
        }
        send_response(resp);
    }

    void send_response(const osr::ServerResponse& resp) {
        auto data = std::make_shared<std::vector<uint8_t>>();
        std::string serialized;
        if (!resp.SerializeToString(&serialized)) {
            std::cerr << "[Session] Failed to serialize response" << std::endl;
            return;
        }

        uint32_t len = static_cast<uint32_t>(serialized.size());
        data->resize(4 + len);
        (*data)[0] = static_cast<uint8_t>((len >> 24) & 0xFF);
        (*data)[1] = static_cast<uint8_t>((len >> 16) & 0xFF);
        (*data)[2] = static_cast<uint8_t>((len >> 8) & 0xFF);
        (*data)[3] = static_cast<uint8_t>(len & 0xFF);
        std::memcpy(data->data() + 4, serialized.data(), len);

        auto self = shared_from_this();
        asio::async_write(socket_, asio::buffer(*data),
            [this, self, data](std::error_code ec, std::size_t /*length*/) {
                if (ec) {
                    std::cerr << "[Session] Write error: "
                              << ec.message() << std::endl;
                }
            });
    }
};

class NetworkServer {
private:
    asio::io_context io_context_;
    tcp::acceptor acceptor_;
    MessageHandler& handler_;
    std::vector<std::thread> threads_;

public:
    NetworkServer(uint16_t port, MessageHandler& handler)
        : acceptor_(io_context_, tcp::endpoint(tcp::v4(), port)),
          handler_(handler) {
        std::cout << "[Network] Listening on port " << port << std::endl;
        accept_loop();
    }

    void run(int thread_count = 2) {
        for (int i = 0; i < thread_count; ++i) {
            threads_.emplace_back([this]() {
                io_context_.run();
            });
        }
        for (auto& t : threads_) {
            t.join();
        }
    }

    void stop() {
        io_context_.stop();
        for (auto& t : threads_) {
            if (t.joinable()) {
                t.join();
            }
        }
        threads_.clear();
        std::cout << "[Network] Server stopped" << std::endl;
    }

private:
    void accept_loop() {
        acceptor_.async_accept(
            [this](std::error_code ec, tcp::socket socket) {
                if (!ec) {
                    std::make_shared<Session>(std::move(socket), handler_)->start();
                } else {
                    std::cerr << "[Network] Accept error: "
                              << ec.message() << std::endl;
                }
                accept_loop();
            });
    }
};
