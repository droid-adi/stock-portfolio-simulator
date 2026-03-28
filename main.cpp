// #define CPPHTTPLIB_OPENSSL_SUPPORT
#include "libs/httplib.h"
#include "libs/json.hpp"
#include "db.h"
#include "simulator.h"
#include "portfolio.h"
#include <thread>
#include <chrono>
#include <mutex>
#include <atomic>
#include <sstream>
#include <iomanip>

using json = nlohmann::json;

// ── globals ──────────────────────────────────────────────────────────────────
Database db("portfolio.db");
PriceSimulator simulator;
Portfolio portfolio(db);
std::mutex priceMutex;
std::atomic<bool> liveMode{false};
std::string apiKey = "";   // set via POST /api/config

// ── helpers ──────────────────────────────────────────────────────────────────
std::string fmt(double v, int prec = 2) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(prec) << v;
    return ss.str();
}

void addCors(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin",  "*");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
}

// ── price-tick thread ─────────────────────────────────────────────────────────
void priceTicker() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(5));
        if (!liveMode) {
            std::lock_guard<std::mutex> lock(priceMutex);
            simulator.tick();

            // persist to history
            auto prices = simulator.getAllPrices();
            for (auto& [sym, price] : prices) {
                db.execute("INSERT INTO price_history (symbol, price) VALUES ('" +
                           sym + "', " + fmt(price) + ")");
            }
        }
    }
}

// ── live-price fetch (Alpha Vantage) ─────────────────────────────────────────
double fetchLivePrice(const std::string& symbol) {
    httplib::SSLClient cli("www.alphavantage.co");
    cli.set_connection_timeout(5);
    std::string path = "/query?function=GLOBAL_QUOTE&symbol=" + symbol + "&apikey=" + apiKey;
    auto res = cli.Get(path.c_str());
    if (res && res->status == 200) {
        try {
            auto j = json::parse(res->body);
            std::string price = j["Global Quote"]["05. price"];
            return std::stod(price);
        } catch (...) {}
    }
    return -1.0;
}

// ── main ─────────────────────────────────────────────────────────────────────
int main() {
    db.initSchema();

    // start background price ticker
    std::thread ticker(priceTicker);
    ticker.detach();

    httplib::Server svr;

    // serve frontend files
    svr.set_mount_point("/", "./frontend");

    // ── OPTIONS (CORS preflight) ──────────────────────────────────────────────
    svr.Options(".*", [](const httplib::Request&, httplib::Response& res) {
        addCors(res);
        res.status = 204;
    });

    // ── GET /api/prices ───────────────────────────────────────────────────────
    svr.Get("/api/prices", [](const httplib::Request&, httplib::Response& res) {
        addCors(res);
        json result = json::array();
        std::lock_guard<std::mutex> lock(priceMutex);

        for (auto& sym : simulator.getSymbols()) {
            double price;
            if (liveMode && !apiKey.empty()) {
                price = fetchLivePrice(sym);
                if (price < 0) price = simulator.getPrice(sym);
            } else {
                price = simulator.getPrice(sym);
            }
            result.push_back({{"symbol", sym}, {"price", fmt(price)}});
        }

        res.set_content(result.dump(), "application/json");
    });

    // ── GET /api/portfolio ────────────────────────────────────────────────────
    svr.Get("/api/portfolio", [](const httplib::Request&, httplib::Response& res) {
        addCors(res);
        std::lock_guard<std::mutex> lock(priceMutex);
        auto prices = simulator.getAllPrices();
        auto holdings = portfolio.getHoldings(prices);
        double cash = portfolio.getCashBalance();

        double totalValue = cash;
        json holdingsJson = json::array();
        for (auto& h : holdings) {
            totalValue += h.totalValue;
            holdingsJson.push_back({
                {"symbol",     h.symbol},
                {"quantity",   fmt(h.quantity)},
                {"avgCost",    fmt(h.avgCost)},
                {"currentPrice", fmt(h.currentPrice)},
                {"totalValue", fmt(h.totalValue)},
                {"pnl",        fmt(h.pnl)},
                {"pnlPercent", fmt(h.pnlPercent)}
            });
        }

        json result = {
            {"cash",       fmt(cash)},
            {"totalValue", fmt(totalValue)},
            {"holdings",   holdingsJson}
        };
        res.set_content(result.dump(), "application/json");
    });

    // ── POST /api/trade ───────────────────────────────────────────────────────
    svr.Post("/api/trade", [](const httplib::Request& req, httplib::Response& res) {
        addCors(res);
        try {
            auto body = json::parse(req.body);
            std::string symbol = body["symbol"];
            std::string type   = body["type"];
            double quantity    = body["quantity"];

            std::lock_guard<std::mutex> lock(priceMutex);
            double price = simulator.getPrice(symbol);
            if (liveMode && !apiKey.empty()) {
                double lp = fetchLivePrice(symbol);
                if (lp > 0) price = lp;
            }

            TradeResult tr;
            if (type == "BUY")       tr = portfolio.buy(symbol, quantity, price);
            else if (type == "SELL") tr = portfolio.sell(symbol, quantity, price);
            else                     tr = {false, "Invalid trade type"};

            json result = {{"success", tr.success}, {"message", tr.message}};
            res.set_content(result.dump(), "application/json");
        } catch (std::exception& e) {
            json err = {{"success", false}, {"message", std::string(e.what())}};
            res.set_content(err.dump(), "application/json");
            res.status = 400;
        }
    });

    // ── GET /api/transactions ─────────────────────────────────────────────────
    svr.Get("/api/transactions", [](const httplib::Request&, httplib::Response& res) {
        addCors(res);
        auto txns = portfolio.getTransactions();
        json result = json::array();
        for (auto& t : txns) result.push_back(t);
        res.set_content(result.dump(), "application/json");
    });

    // ── GET /api/history?symbol=AAPL ─────────────────────────────────────────
    svr.Get("/api/history", [](const httplib::Request& req, httplib::Response& res) {
        addCors(res);
        std::string symbol = req.get_param_value("symbol");
        sqlite3_stmt* stmt;
        std::string sql = "SELECT price, timestamp FROM price_history WHERE symbol = '" +
                          symbol + "' ORDER BY timestamp DESC LIMIT 100";
        json result = json::array();
        if (sqlite3_prepare_v2(db.db, sql.c_str(), -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                result.push_back({
                    {"price", sqlite3_column_double(stmt, 0)},
                    {"time",  reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1))}
                });
            }
        }
        sqlite3_finalize(stmt);
        res.set_content(result.dump(), "application/json");
    });

    // ── POST /api/config ──────────────────────────────────────────────────────
    svr.Post("/api/config", [](const httplib::Request& req, httplib::Response& res) {
        addCors(res);
        auto body = json::parse(req.body);
        if (body.contains("apiKey"))  apiKey  = body["apiKey"];
        if (body.contains("liveMode")) liveMode = body["liveMode"].get<bool>();
        json result = {{"success", true}, {"liveMode", liveMode.load()}, {"hasApiKey", !apiKey.empty()}};
        res.set_content(result.dump(), "application/json");
    });

    // ── GET /api/status ───────────────────────────────────────────────────────
    svr.Get("/api/status", [](const httplib::Request&, httplib::Response& res) {
        addCors(res);
        json result = {{"liveMode", liveMode.load()}, {"hasApiKey", !apiKey.empty()}};
        res.set_content(result.dump(), "application/json");
    });

    std::cout << "Stock Portfolio Simulator running at http://localhost:8080\n";
    std::cout << "Open your browser and go to http://localhost:8080\n";
    svr.listen("0.0.0.0", 8080);
}