#pragma once

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/bio.h>
#include <openssl/err.h>

#include <string>
#include <vector>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <ctime>

struct JWTClaims {
    int user_id = -1;
    std::string username;
    int64_t issued_at = 0;
    int64_t expires_at = 0;
    std::string type;
};

class JWTVerifier {
private:
    EVP_PKEY* public_key_ = nullptr;

public:
    explicit JWTVerifier(const std::string& public_key_path) {
        FILE* fp = fopen(public_key_path.c_str(), "r");
        if (!fp) {
            throw std::runtime_error("Cannot open JWT public key: " + public_key_path);
        }
        public_key_ = PEM_read_PUBKEY(fp, nullptr, nullptr, nullptr);
        fclose(fp);
        if (!public_key_) {
            throw std::runtime_error("Failed to parse JWT public key");
        }
    }

    ~JWTVerifier() {
        if (public_key_) {
            EVP_PKEY_free(public_key_);
        }
    }

    JWTVerifier(const JWTVerifier&) = delete;
    JWTVerifier& operator=(const JWTVerifier&) = delete;

    /**
     * Verify a JWT token and extract claims.
     * Returns true if signature is valid and token is not expired.
     */
    bool verify(const std::string& token, JWTClaims& claims) const {
        // Split into header.payload.signature
        auto first_dot = token.find('.');
        if (first_dot == std::string::npos) return false;
        auto second_dot = token.find('.', first_dot + 1);
        if (second_dot == std::string::npos) return false;

        std::string header_b64 = token.substr(0, first_dot);
        std::string payload_b64 = token.substr(first_dot + 1, second_dot - first_dot - 1);
        std::string signature_b64 = token.substr(second_dot + 1);

        // Verify RS256 signature over "header.payload"
        std::string signed_data = token.substr(0, second_dot);
        std::vector<uint8_t> signature = base64url_decode(signature_b64);

        if (!verify_rs256(signed_data, signature)) {
            return false;
        }

        // Decode and parse payload
        std::vector<uint8_t> payload_bytes = base64url_decode(payload_b64);
        std::string payload_json(payload_bytes.begin(), payload_bytes.end());

        if (!parse_claims(payload_json, claims)) {
            return false;
        }

        // Check expiration
        int64_t now = static_cast<int64_t>(std::time(nullptr));
        if (claims.expires_at > 0 && now >= claims.expires_at) {
            return false;
        }

        // Check token type
        if (claims.type != "access") {
            return false;
        }

        return true;
    }

private:
    bool verify_rs256(const std::string& data,
                      const std::vector<uint8_t>& signature) const {
        EVP_MD_CTX* ctx = EVP_MD_CTX_new();
        if (!ctx) return false;

        bool ok = false;
        if (EVP_DigestVerifyInit(ctx, nullptr, EVP_sha256(), nullptr, public_key_) == 1) {
            if (EVP_DigestVerifyUpdate(ctx, data.data(), data.size()) == 1) {
                int rc = EVP_DigestVerifyFinal(ctx, signature.data(), signature.size());
                ok = (rc == 1);
            }
        }

        EVP_MD_CTX_free(ctx);
        return ok;
    }

    /**
     * Minimal JSON claim extraction. Handles the specific fields we need
     * without a full JSON parser.
     */
    static bool parse_claims(const std::string& json, JWTClaims& claims) {
        claims.user_id = extract_int(json, "\"sub\"");
        claims.username = extract_string(json, "\"username\"");
        claims.issued_at = extract_int(json, "\"iat\"");
        claims.expires_at = extract_int(json, "\"exp\"");
        claims.type = extract_string(json, "\"type\"");
        return claims.user_id >= 0;
    }

    static std::string extract_string(const std::string& json, const std::string& key) {
        auto pos = json.find(key);
        if (pos == std::string::npos) return "";

        // Find the colon after the key
        pos = json.find(':', pos + key.size());
        if (pos == std::string::npos) return "";

        // Find opening quote
        pos = json.find('"', pos + 1);
        if (pos == std::string::npos) return "";

        auto end = json.find('"', pos + 1);
        if (end == std::string::npos) return "";

        return json.substr(pos + 1, end - pos - 1);
    }

    static int64_t extract_int(const std::string& json, const std::string& key) {
        auto pos = json.find(key);
        if (pos == std::string::npos) return -1;

        pos = json.find(':', pos + key.size());
        if (pos == std::string::npos) return -1;

        // Skip whitespace
        pos++;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;

        // Parse integer
        std::string num;
        while (pos < json.size() && (json[pos] >= '0' && json[pos] <= '9')) {
            num += json[pos++];
        }

        if (num.empty()) return -1;
        return std::stoll(num);
    }

    static std::vector<uint8_t> base64url_decode(const std::string& input) {
        // Convert base64url to standard base64
        std::string b64 = input;
        for (auto& c : b64) {
            if (c == '-') c = '+';
            else if (c == '_') c = '/';
        }
        // Add padding
        while (b64.size() % 4 != 0) {
            b64 += '=';
        }

        BIO* b64_bio = BIO_new(BIO_f_base64());
        BIO_set_flags(b64_bio, BIO_FLAGS_BASE64_NO_NL);

        BIO* mem_bio = BIO_new_mem_buf(b64.data(), static_cast<int>(b64.size()));
        BIO_push(b64_bio, mem_bio);

        std::vector<uint8_t> output(b64.size());
        int decoded_len = BIO_read(b64_bio, output.data(), static_cast<int>(output.size()));
        BIO_free_all(b64_bio);

        if (decoded_len < 0) return {};
        output.resize(static_cast<size_t>(decoded_len));
        return output;
    }
};
