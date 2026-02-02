#pragma once

#include "osr_messages.pb.h"
#include "database.h"
#include "user_auth.h"
#include "jwt_verifier.h"
#include <iostream>
#include <memory>

class MessageHandler {
private:
    OSR::Database* db_;
    OSR::UserAuth* auth_;
    std::unique_ptr<JWTVerifier> jwt_verifier_;

public:
    MessageHandler(OSR::Database* db, OSR::UserAuth* auth,
                   const std::string& jwt_public_key_path = "certs/jwt_public.pem")
        : db_(db), auth_(auth) {
        try {
            jwt_verifier_ = std::make_unique<JWTVerifier>(jwt_public_key_path);
            std::cout << "[MessageHandler] JWT verifier loaded" << std::endl;
        } catch (const std::exception& e) {
            std::cerr << "[MessageHandler] WARNING: JWT verifier not available: "
                      << e.what() << std::endl;
        }
    }

    /**
     * Handle JWT token authentication.
     * Returns a ServerResponse with user_id set on success.
     * The caller (Session) should track the authenticated user_id.
     */
    osr::ServerResponse handleTokenAuth(const osr::TokenAuthRequest& req,
                                        int& out_user_id) {
        osr::ServerResponse resp;
        out_user_id = -1;

        if (!jwt_verifier_) {
            resp.set_success(false);
            resp.set_message("JWT verification not available");
            return resp;
        }

        JWTClaims claims;
        if (!jwt_verifier_->verify(req.jwt_token(), claims)) {
            resp.set_success(false);
            resp.set_message("Invalid or expired token");
            return resp;
        }

        out_user_id = claims.user_id;
        resp.set_success(true);
        resp.set_message("Authenticated as " + claims.username);
        resp.set_user_id(claims.user_id);
        return resp;
    }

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
