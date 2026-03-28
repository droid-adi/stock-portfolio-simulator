#pragma once
#include "db.h"
#include <string>
#include <vector>
#include <map>

struct Holding {
    std::string symbol;
    double quantity;
    double avgCost;
    double currentPrice;
    double totalValue;
    double pnl;
    double pnlPercent;
};

struct TradeResult {
    bool success;
    std::string message;
};

class Portfolio {
private:
    Database& db;

public:
    Portfolio(Database& database) : db(database) {}

    double getCashBalance(int userId = 1) {
        sqlite3_stmt* stmt;
        double balance = 0.0;
        std::string sql = "SELECT cash_balance FROM users WHERE id = " + std::to_string(userId);
        if (sqlite3_prepare_v2(db.db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW)
                balance = sqlite3_column_double(stmt, 0);
        }
        sqlite3_finalize(stmt);
        return balance;
    }

    TradeResult buy(const std::string& symbol, double quantity, double price, int userId = 1) {
        double cost = quantity * price;
        double balance = getCashBalance(userId);

        if (balance < cost)
            return {false, "Insufficient funds. Need $" + std::to_string(cost) + ", have $" + std::to_string(balance)};

        // Deduct cash
        std::string updateCash = "UPDATE users SET cash_balance = cash_balance - " +
            std::to_string(cost) + " WHERE id = " + std::to_string(userId);
        db.execute(updateCash);

        // Update or insert holding
        sqlite3_stmt* stmt;
        std::string checkSql = "SELECT id, quantity, avg_cost FROM holdings WHERE user_id = " +
            std::to_string(userId) + " AND symbol = '" + symbol + "'";

        if (sqlite3_prepare_v2(db.db, checkSql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                int holdingId = sqlite3_column_int(stmt, 0);
                double existingQty = sqlite3_column_double(stmt, 1);
                double existingAvg = sqlite3_column_double(stmt, 2);
                double newQty = existingQty + quantity;
                double newAvg = ((existingQty * existingAvg) + cost) / newQty;
                sqlite3_finalize(stmt);

                db.execute("UPDATE holdings SET quantity = " + std::to_string(newQty) +
                    ", avg_cost = " + std::to_string(newAvg) +
                    " WHERE id = " + std::to_string(holdingId));
            } else {
                sqlite3_finalize(stmt);
                db.execute("INSERT INTO holdings (user_id, symbol, quantity, avg_cost) VALUES (" +
                    std::to_string(userId) + ", '" + symbol + "', " +
                    std::to_string(quantity) + ", " + std::to_string(price) + ")");
            }
        }

        // Log transaction
        db.execute("INSERT INTO transactions (user_id, symbol, type, quantity, price) VALUES (" +
            std::to_string(userId) + ", '" + symbol + "', 'BUY', " +
            std::to_string(quantity) + ", " + std::to_string(price) + ")");

        return {true, "Bought " + std::to_string(quantity) + " shares of " + symbol};
    }

    TradeResult sell(const std::string& symbol, double quantity, double price, int userId = 1) {
        sqlite3_stmt* stmt;
        std::string checkSql = "SELECT id, quantity FROM holdings WHERE user_id = " +
            std::to_string(userId) + " AND symbol = '" + symbol + "'";

        double existingQty = 0;
        int holdingId = -1;

        if (sqlite3_prepare_v2(db.db, checkSql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            if (sqlite3_step(stmt) == SQLITE_ROW) {
                holdingId = sqlite3_column_int(stmt, 0);
                existingQty = sqlite3_column_double(stmt, 1);
            }
        }
        sqlite3_finalize(stmt);

        if (holdingId == -1 || existingQty < quantity)
            return {false, "Not enough shares to sell"};

        double proceeds = quantity * price;

        // Add cash
        db.execute("UPDATE users SET cash_balance = cash_balance + " +
            std::to_string(proceeds) + " WHERE id = " + std::to_string(userId));

        // Update holding
        double newQty = existingQty - quantity;
        if (newQty < 0.001)
            db.execute("DELETE FROM holdings WHERE id = " + std::to_string(holdingId));
        else
            db.execute("UPDATE holdings SET quantity = " + std::to_string(newQty) +
                " WHERE id = " + std::to_string(holdingId));

        // Log transaction
        db.execute("INSERT INTO transactions (user_id, symbol, type, quantity, price) VALUES (" +
            std::to_string(userId) + ", '" + symbol + "', 'SELL', " +
            std::to_string(quantity) + ", " + std::to_string(price) + ")");

        return {true, "Sold " + std::to_string(quantity) + " shares of " + symbol};
    }

    std::vector<Holding> getHoldings(const std::map<std::string, double>& prices, int userId = 1) {
        std::vector<Holding> holdings;
        sqlite3_stmt* stmt;
        std::string sql = "SELECT symbol, quantity, avg_cost FROM holdings WHERE user_id = " + std::to_string(userId);

        if (sqlite3_prepare_v2(db.db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                Holding h;
                h.symbol = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                h.quantity = sqlite3_column_double(stmt, 1);
                h.avgCost = sqlite3_column_double(stmt, 2);

                auto it = prices.find(h.symbol);
                h.currentPrice = (it != prices.end()) ? it->second : h.avgCost;
                h.totalValue = h.quantity * h.currentPrice;
                h.pnl = h.totalValue - (h.quantity * h.avgCost);
                h.pnlPercent = ((h.currentPrice - h.avgCost) / h.avgCost) * 100.0;
                holdings.push_back(h);
            }
        }
        sqlite3_finalize(stmt);
        return holdings;
    }

    std::vector<std::map<std::string, std::string>> getTransactions(int userId = 1) {
        std::vector<std::map<std::string, std::string>> txns;
        sqlite3_stmt* stmt;
        std::string sql = "SELECT symbol, type, quantity, price, timestamp FROM transactions WHERE user_id = " +
            std::to_string(userId) + " ORDER BY timestamp DESC LIMIT 50";

        if (sqlite3_prepare_v2(db.db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                std::map<std::string, std::string> txn;
                txn["symbol"]    = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 0));
                txn["type"]      = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
                txn["quantity"]  = std::to_string(sqlite3_column_double(stmt, 2));
                txn["price"]     = std::to_string(sqlite3_column_double(stmt, 3));
                txn["timestamp"] = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
                txns.push_back(txn);
            }
        }
        sqlite3_finalize(stmt);
        return txns;
    }
};