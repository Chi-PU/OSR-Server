#pragma once

#include <pqxx/pqxx>
#include <string>
#include <memory>
#include <stdexcept>
#include <fstream>
#include <sstream>
#include <map>

namespace OSR {

/**
 * Database configuration structure
 */
struct DatabaseConfig {
    std::string host = "localhost";
    std::string port = "5432";
    std::string database = "osr_game";
    std::string user = "osr_app";
    std::string password;
    std::string ssl_mode = "prefer";
    int connect_timeout = 10;
    
    /**
     * Load configuration from INI file
     */
    static DatabaseConfig loadFromFile(const std::string& filename) {
        DatabaseConfig config;
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open config file: " + filename);
        }
        
        std::string line, section;
        while (std::getline(file, line)) {
            // Remove whitespace
            line.erase(0, line.find_first_not_of(" \t\r\n"));
            line.erase(line.find_last_not_of(" \t\r\n") + 1);
            
            // Skip comments and empty lines
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            
            // Section header
            if (line[0] == '[' && line.back() == ']') {
                section = line.substr(1, line.length() - 2);
                continue;
            }
            
            // Key-value pair
            size_t pos = line.find('=');
            if (pos != std::string::npos && section == "database") {
                std::string key = line.substr(0, pos);
                std::string value = line.substr(pos + 1);
                
                // Trim whitespace
                key.erase(0, key.find_first_not_of(" \t"));
                key.erase(key.find_last_not_of(" \t") + 1);
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t") + 1);
                
                if (key == "host") config.host = value;
                else if (key == "port") config.port = value;
                else if (key == "database") config.database = value;
                else if (key == "user") config.user = value;
                else if (key == "password") config.password = value;
            }
        }
        
        if (config.password.empty()) {
            throw std::runtime_error("Password not found in config file");
        }
        
        return config;
    }
    
    /**
     * Get connection string for libpqxx
     */
    std::string getConnectionString() const {
        std::ostringstream oss;
        oss << "host=" << host
            << " port=" << port
            << " dbname=" << database
            << " user=" << user
            << " password=" << password
            << " connect_timeout=" << connect_timeout
            << " sslmode=" << ssl_mode;
        return oss.str();
    }
};

/**
 * Database connection manager with connection pooling
 */
class Database {
private:
    DatabaseConfig config_;
    std::unique_ptr<pqxx::connection> conn_;
    
public:
    /**
     * Constructor - initializes database connection
     */
    explicit Database(const std::string& config_file = "db_config.ini") {
        config_ = DatabaseConfig::loadFromFile(config_file);
        connect();
    }
    
    /**
     * Establish database connection
     */
    void connect() {
        try {
            conn_ = std::make_unique<pqxx::connection>(config_.getConnectionString());
            
            if (!conn_->is_open()) {
                throw std::runtime_error("Failed to connect to database");
            }
            
            // Test connection
            pqxx::work txn(*conn_);
            txn.exec("SELECT 1");
            txn.commit();
            
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Database connection error: ") + e.what());
        }
    }
    
    /**
     * Check if connection is alive
     */
    bool isConnected() const {
        return conn_ && conn_->is_open();
    }
    
    /**
     * Get raw connection (use with caution)
     */
    pqxx::connection& getConnection() {
        if (!isConnected()) {
            throw std::runtime_error("Database not connected");
        }
        return *conn_;
    }
    
    /**
     * Execute a query and return results
     */
    pqxx::result executeQuery(const std::string& query) {
        if (!isConnected()) {
            connect();
        }
        
        try {
            pqxx::nontransaction txn(*conn_);
            return txn.exec(query);
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Query execution error: ") + e.what());
        }
    }
    
    /**
     * Execute a transaction with automatic rollback on error
     */
    template<typename Func>
    auto executeTransaction(Func func) -> decltype(func(std::declval<pqxx::work&>())) {
        if (!isConnected()) {
            connect();
        }
        
        try {
            pqxx::work txn(*conn_);
            auto result = func(txn);
            txn.commit();
            return result;
        } catch (const std::exception& e) {
            throw std::runtime_error(std::string("Transaction error: ") + e.what());
        }
    }
    
    /**
     * Prepared statement helper
     */
    class PreparedStatement {
    private:
        pqxx::connection& conn_;
        std::string name_;
        
    public:
        PreparedStatement(pqxx::connection& conn, 
                         const std::string& name,
                         const std::string& query)
            : conn_(conn), name_(name) {
            conn_.prepare(name, query);
        }
        
        template<typename... Args>
        pqxx::result execute(Args&&... args) {
            pqxx::work txn(conn_);
            auto result = txn.exec_prepared(name_, std::forward<Args>(args)...);
            txn.commit();
            return result;
        }
    };
    
    /**
     * Create a prepared statement
     */
    PreparedStatement prepare(const std::string& name, const std::string& query) {
        return PreparedStatement(getConnection(), name, query);
    }
    
    /**
     * Close connection
     */
    void close() {
        if (conn_) {
            conn_->close();
        }
    }
    
    /**
     * Destructor
     */
    ~Database() {
        close();
    }
    
    // Prevent copying
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    
    // Allow moving
    Database(Database&&) = default;
    Database& operator=(Database&&) = default;
};

} // namespace OSR
