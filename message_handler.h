#pragma once

#include "osr_messages.pb.h"
#include "database.h"
#include "user_auth.h"
#include <iostream>

class MessageHandler {
private:
    OSR::Database* db_;
    OSR::UserAuth* auth_;

public:
    MessageHandler(OSR::Database* db, OSR::UserAuth* auth)
        : db_(db), auth_(auth) {}

    osr::ServerResponse handleLogin(const osr::LoginRequest& req) {
        osr::ServerResponse resp;
        try {
            int userId = auth_->authenticateUser(req.username(), req.password());
            if (userId >= 0) {
                resp.set_success(true);
                resp.set_message("Login successful");
                resp.set_user_id(userId);
            } else {
                resp.set_success(false);
                resp.set_message("Invalid username or password");
            }
        } catch (const std::exception& e) {
            resp.set_success(false);
            resp.set_message(std::string("Login error: ") + e.what());
        }
        return resp;
    }

    osr::ServerResponse handleGachaPull(const osr::GachaPullRequest& req) {
        osr::ServerResponse resp;
        try {
            // Placeholder: validate user exists and has resources
            std::cout << "[GachaPull] user_id=" << req.user_id()
                      << " pull_count=" << req.pull_count() << std::endl;
            resp.set_success(true);
            resp.set_message("Gacha pull processed (placeholder)");
            resp.set_user_id(req.user_id());
        } catch (const std::exception& e) {
            resp.set_success(false);
            resp.set_message(std::string("Gacha error: ") + e.what());
        }
        return resp;
    }

    osr::ServerResponse handleGameAction(const osr::GameActionRequest& req) {
        osr::ServerResponse resp;
        try {
            // Placeholder: process game action
            std::cout << "[GameAction] user_id=" << req.user_id()
                      << " choice=" << req.choice()
                      << " scenario_id=" << req.scenario_id() << std::endl;
            resp.set_success(true);
            resp.set_message("Game action processed (placeholder)");
            resp.set_user_id(req.user_id());
        } catch (const std::exception& e) {
            resp.set_success(false);
            resp.set_message(std::string("Game action error: ") + e.what());
        }
        return resp;
    }
};
