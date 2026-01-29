-- OSR Gacha Game Database Schema
-- Focus: User data collection and security

-- Create database
-- Run this separately: CREATE DATABASE osr_game;

-- Connect to the database
\c osr_game;

-- Enable UUID extension for better ID generation
CREATE EXTENSION IF NOT EXISTS "uuid-ossp";

-- Enable pgcrypto for encryption functions
CREATE EXTENSION IF NOT EXISTS "pgcrypto";

-- ============================================
-- USERS TABLE - Core user authentication
-- ============================================
CREATE TABLE Users (
    UserID SERIAL PRIMARY KEY,
    UUID UUID NOT NULL DEFAULT uuid_generate_v4(),
    Password VARCHAR(255) NOT NULL, -- Store bcrypt/argon2 hash
    Name VARCHAR(100) NOT NULL,
    Country VARCHAR(100),
    CreateTime TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    Server VARCHAR(50),
    Salt VARCHAR(64) NOT NULL, -- Custom salt for additional security layer
    CONSTRAINT unique_username UNIQUE (Name),
    CONSTRAINT unique_uuid UNIQUE (UUID)
);

-- Index for faster login lookups
CREATE INDEX idx_users_name ON Users(Name);
CREATE INDEX idx_users_uuid ON Users(UUID);
CREATE INDEX idx_users_country ON Users(Country);

-- ============================================
-- CATALOG TABLES - Game content definitions
-- ============================================

-- Character catalog (templates)
CREATE TABLE CatalogCharacters (
    CCharID SERIAL PRIMARY KEY,
    Name VARCHAR(100) NOT NULL UNIQUE,
    Rarity VARCHAR(20) NOT NULL CHECK (Rarity IN ('Common', 'Rare', 'Epic', 'Legendary', 'Mythic')),
    Path VARCHAR(255), -- Asset path or character type
    Type VARCHAR(50)
);

CREATE INDEX idx_catalog_characters_rarity ON CatalogCharacters(Rarity);

-- Item catalog (templates)
CREATE TABLE CatalogItems (
    CItemID SERIAL PRIMARY KEY,
    Effect TEXT -- JSON or description of item effects
);

-- ============================================
-- USER-OWNED DATA - Player's actual game data
-- ============================================

-- Player's characters (instances)
CREATE TABLE Characters (
    CharID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    CCharID INTEGER NOT NULL REFERENCES CatalogCharacters(CCharID),
    TimeAquire TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_char_user FOREIGN KEY (UserID) REFERENCES Users(UserID),
    CONSTRAINT fk_char_catalog FOREIGN KEY (CCharID) REFERENCES CatalogCharacters(CCharID)
);

CREATE INDEX idx_characters_user ON Characters(UserID);
CREATE INDEX idx_characters_catalog ON Characters(CCharID);

-- Player's items (instances)
CREATE TABLE Items (
    ItemID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    CItemID INTEGER NOT NULL REFERENCES CatalogItems(CItemID),
    Amount INTEGER NOT NULL DEFAULT 1 CHECK (Amount >= 0),
    CONSTRAINT fk_item_user FOREIGN KEY (UserID) REFERENCES Users(UserID),
    CONSTRAINT fk_item_catalog FOREIGN KEY (CItemID) REFERENCES CatalogItems(CItemID)
);

CREATE INDEX idx_items_user ON Items(UserID);

-- ============================================
-- CURRENCY SYSTEM
-- ============================================
CREATE TABLE Currency (
    CurrencyID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    SJades INTEGER NOT NULL DEFAULT 0 CHECK (SJades >= 0), -- Premium currency
    Stamina INTEGER NOT NULL DEFAULT 100 CHECK (Stamina >= 0),
    Credits INTEGER NOT NULL DEFAULT 0 CHECK (Credits >= 0), -- Soft currency
    OShards INTEGER NOT NULL DEFAULT 0 CHECK (OShards >= 0), -- Special currency
    CONSTRAINT fk_currency_user FOREIGN KEY (UserID) REFERENCES Users(UserID),
    CONSTRAINT unique_user_currency UNIQUE (UserID)
);

CREATE INDEX idx_currency_user ON Currency(UserID);

-- ============================================
-- GACHA SYSTEM - Bundles and Transactions
-- ============================================
CREATE TABLE Bundles (
    BundleID SERIAL PRIMARY KEY,
    Amount DECIMAL(10, 2) NOT NULL CHECK (Amount > 0), -- Real money price
    Type VARCHAR(50) NOT NULL -- What the bundle contains
);

CREATE TABLE Transactions (
    TransID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    BundleID INTEGER NOT NULL REFERENCES Bundles(BundleID),
    Time TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    Status VARCHAR(20) NOT NULL CHECK (Status IN ('Pending', 'Completed', 'Failed', 'Refunded')),
    Type VARCHAR(50) NOT NULL, -- Purchase type
    CONSTRAINT fk_trans_user FOREIGN KEY (UserID) REFERENCES Users(UserID),
    CONSTRAINT fk_trans_bundle FOREIGN KEY (BundleID) REFERENCES Bundles(BundleID)
);

CREATE INDEX idx_transactions_user ON Transactions(UserID);
CREATE INDEX idx_transactions_status ON Transactions(Status);
CREATE INDEX idx_transactions_time ON Transactions(Time);

-- ============================================
-- GACHA HISTORY - Track character acquisitions
-- ============================================
CREATE TABLE GachaHistory (
    GHistoryID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    CharacterID INTEGER NOT NULL REFERENCES Characters(CharID) ON DELETE CASCADE,
    Time TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_gacha_user FOREIGN KEY (UserID) REFERENCES Users(UserID),
    CONSTRAINT fk_gacha_char FOREIGN KEY (CharacterID) REFERENCES Characters(CharID)
);

CREATE INDEX idx_gacha_history_user ON GachaHistory(UserID);
CREATE INDEX idx_gacha_history_time ON GachaHistory(Time);

-- ============================================
-- PARTY SYSTEM - Player's team compositions
-- ============================================
CREATE TABLE Party (
    PartyID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    Name VARCHAR(100) NOT NULL,
    IsActive BOOLEAN NOT NULL DEFAULT FALSE,
    CONSTRAINT fk_party_user FOREIGN KEY (UserID) REFERENCES Users(UserID)
);

CREATE INDEX idx_party_user ON Party(UserID);

CREATE TABLE PartyMembers (
    PMemberID SERIAL PRIMARY KEY,
    PartyID INTEGER NOT NULL REFERENCES Party(PartyID) ON DELETE CASCADE,
    CharacterID INTEGER NOT NULL REFERENCES Characters(CharID) ON DELETE CASCADE,
    Slot INTEGER NOT NULL CHECK (Slot >= 1 AND Slot <= 4), -- Assuming 4-member parties
    CONSTRAINT fk_pmember_party FOREIGN KEY (PartyID) REFERENCES Party(PartyID),
    CONSTRAINT fk_pmember_char FOREIGN KEY (CharacterID) REFERENCES Characters(CharID),
    CONSTRAINT unique_party_slot UNIQUE (PartyID, Slot),
    CONSTRAINT unique_char_in_party UNIQUE (PartyID, CharacterID)
);

CREATE INDEX idx_party_members_party ON PartyMembers(PartyID);

-- ============================================
-- BATTLE SYSTEM
-- ============================================
CREATE TABLE Battles (
    BattleID SERIAL PRIMARY KEY,
    UserID INTEGER NOT NULL REFERENCES Users(UserID) ON DELETE CASCADE,
    BuffID INTEGER, -- Will reference Buffs table
    PartyID INTEGER NOT NULL REFERENCES Party(PartyID),
    TimeStart TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    TimeEnd TIMESTAMP,
    Status VARCHAR(20) CHECK (Status IN ('WinLose', 'InProgress', 'Abandoned')),
    Mode VARCHAR(50) NOT NULL, -- PvE, PvP, Raid, etc.
    CONSTRAINT fk_battle_user FOREIGN KEY (UserID) REFERENCES Users(UserID),
    CONSTRAINT fk_battle_party FOREIGN KEY (PartyID) REFERENCES Party(PartyID)
);

CREATE INDEX idx_battles_user ON Battles(UserID);
CREATE INDEX idx_battles_status ON Battles(Status);

CREATE TABLE Buffs (
    BuffID SERIAL PRIMARY KEY,
    BattleID INTEGER NOT NULL REFERENCES Battles(BattleID) ON DELETE CASCADE,
    ItemID INTEGER NOT NULL REFERENCES Items(ItemID),
    Time TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_buff_battle FOREIGN KEY (BattleID) REFERENCES Battles(BattleID),
    CONSTRAINT fk_buff_item FOREIGN KEY (ItemID) REFERENCES Items(ItemID)
);

CREATE INDEX idx_buffs_battle ON Buffs(BattleID);

-- Add foreign key to Battles now that Buffs exists
ALTER TABLE Battles ADD CONSTRAINT fk_battle_buff FOREIGN KEY (BuffID) REFERENCES Buffs(BuffID);

-- ============================================
-- SECURITY VIEWS - For safer data access
-- ============================================

-- Public user view (no sensitive data)
CREATE VIEW PublicUsers AS
SELECT UserID, UUID, Name, Country, CreateTime, Server
FROM Users;

-- User inventory summary
CREATE VIEW UserInventorySummary AS
SELECT 
    u.UserID,
    u.Name,
    COUNT(DISTINCT c.CharID) as TotalCharacters,
    COUNT(DISTINCT i.ItemID) as TotalItems,
    cur.SJades,
    cur.Stamina,
    cur.Credits,
    cur.OShards
FROM Users u
LEFT JOIN Characters c ON u.UserID = c.UserID
LEFT JOIN Items i ON u.UserID = i.UserID
LEFT JOIN Currency cur ON u.UserID = cur.UserID
GROUP BY u.UserID, u.Name, cur.SJades, cur.Stamina, cur.Credits, cur.OShards;

-- ============================================
-- AUDIT TABLE - Track sensitive operations
-- ============================================
CREATE TABLE AuditLog (
    AuditID SERIAL PRIMARY KEY,
    UserID INTEGER REFERENCES Users(UserID),
    Action VARCHAR(100) NOT NULL,
    TableName VARCHAR(50) NOT NULL,
    RecordID INTEGER,
    OldValue TEXT,
    NewValue TEXT,
    IPAddress INET,
    Timestamp TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
);

CREATE INDEX idx_audit_user ON AuditLog(UserID);
CREATE INDEX idx_audit_time ON AuditLog(Timestamp);
CREATE INDEX idx_audit_action ON AuditLog(Action);

-- ============================================
-- SECURITY FUNCTIONS
-- ============================================

-- Function to log sensitive operations
CREATE OR REPLACE FUNCTION log_user_changes()
RETURNS TRIGGER AS $$
BEGIN
    IF TG_OP = 'UPDATE' THEN
        INSERT INTO AuditLog (UserID, Action, TableName, RecordID, OldValue, NewValue)
        VALUES (NEW.UserID, TG_OP, TG_TABLE_NAME, NEW.UserID, 
                row_to_json(OLD)::TEXT, row_to_json(NEW)::TEXT);
    ELSIF TG_OP = 'DELETE' THEN
        INSERT INTO AuditLog (UserID, Action, TableName, RecordID, OldValue)
        VALUES (OLD.UserID, TG_OP, TG_TABLE_NAME, OLD.UserID, row_to_json(OLD)::TEXT);
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

-- Trigger for Users table changes
CREATE TRIGGER user_audit_trigger
AFTER UPDATE OR DELETE ON Users
FOR EACH ROW EXECUTE FUNCTION log_user_changes();

-- Function to log currency changes
CREATE OR REPLACE FUNCTION log_currency_changes()
RETURNS TRIGGER AS $$
BEGIN
    IF TG_OP = 'UPDATE' AND (
        OLD.SJades != NEW.SJades OR 
        OLD.Credits != NEW.Credits OR 
        OLD.OShards != NEW.OShards
    ) THEN
        INSERT INTO AuditLog (UserID, Action, TableName, RecordID, OldValue, NewValue)
        VALUES (NEW.UserID, 'CURRENCY_CHANGE', TG_TABLE_NAME, NEW.CurrencyID,
                row_to_json(OLD)::TEXT, row_to_json(NEW)::TEXT);
    END IF;
    RETURN NEW;
END;
$$ LANGUAGE plpgsql;

-- Trigger for Currency table changes
CREATE TRIGGER currency_audit_trigger
AFTER UPDATE ON Currency
FOR EACH ROW EXECUTE FUNCTION log_currency_changes();

-- ============================================
-- INITIAL DATA SETUP
-- ============================================

-- Create a default admin user (change password immediately!)
-- Password is hashed version of 'admin123' - CHANGE THIS!
INSERT INTO Users (Name, Password, Salt, Country, Server) 
VALUES ('admin', '$2a$12$LQv3c1yqBWVHxkd0LHAkCOYz6TtxMQJqhN8/LewY5GyYIr.xrfQqO', 
        encode(gen_random_bytes(32), 'hex'), 'US', 'main')
ON CONFLICT (Name) DO NOTHING;

-- Create initial currency record for admin
INSERT INTO Currency (UserID, SJades, Stamina, Credits, OShards)
SELECT UserID, 1000, 100, 10000, 500 FROM Users WHERE Name = 'admin'
ON CONFLICT (UserID) DO NOTHING;

-- ============================================
-- USEFUL QUERIES FOR MONITORING
-- ============================================

-- View recent transactions
CREATE VIEW RecentTransactions AS
SELECT 
    t.TransID,
    u.Name as Username,
    t.BundleID,
    t.Time,
    t.Status,
    t.Type
FROM Transactions t
JOIN Users u ON t.UserID = u.UserID
ORDER BY t.Time DESC
LIMIT 100;

-- View user activity summary
CREATE VIEW UserActivitySummary AS
SELECT 
    u.UserID,
    u.Name,
    COUNT(DISTINCT b.BattleID) as TotalBattles,
    COUNT(DISTINCT t.TransID) as TotalTransactions,
    MAX(b.TimeStart) as LastBattleTime,
    MAX(t.Time) as LastTransactionTime
FROM Users u
LEFT JOIN Battles b ON u.UserID = b.UserID
LEFT JOIN Transactions t ON u.UserID = t.UserID
GROUP BY u.UserID, u.Name;

-- ============================================
-- COMMENTS FOR DOCUMENTATION
-- ============================================

COMMENT ON TABLE Users IS 'Core user authentication and profile data';
COMMENT ON TABLE Currency IS 'User currency balances - monitored for fraud';
COMMENT ON TABLE Transactions IS 'All monetary transactions - kept for audit';
COMMENT ON TABLE AuditLog IS 'Security audit trail for sensitive operations';
COMMENT ON COLUMN Users.Password IS 'Bcrypt/Argon2 hashed password';
COMMENT ON COLUMN Users.Salt IS 'Additional custom salt layer';
