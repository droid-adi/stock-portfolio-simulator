#pragma once
#include <map>
#include <string>
#include <random>
#include <cmath>

struct StockConfig {
    double basePrice;
    double volatility;  // higher = more volatile
    double drift;       // slight upward or downward trend
};

class PriceSimulator {
private:
    std::map<std::string, double> currentPrices;
    std::map<std::string, StockConfig> configs;
    std::mt19937 rng;
    std::normal_distribution<double> dist;

public:
    PriceSimulator() : rng(std::random_device{}()), dist(0.0, 1.0) {
        configs = {
            {"AAPL",  {189.0,  0.015, 0.0002}},
            {"TSLA",  {245.0,  0.035, 0.0001}},
            {"GOOGL", {175.0,  0.018, 0.0002}},
            {"MSFT",  {415.0,  0.014, 0.0003}},
            {"AMZN",  {195.0,  0.020, 0.0002}},
            {"NVDA",  {875.0,  0.040, 0.0005}},
            {"META",  {510.0,  0.022, 0.0002}},
            {"NFLX",  {625.0,  0.025, 0.0001}},
        };

        for (auto& [symbol, cfg] : configs) {
            currentPrices[symbol] = cfg.basePrice;
        }
    }

    void tick() {
        for (auto& [symbol, price] : currentPrices) {
            auto& cfg = configs[symbol];
            double shock = dist(rng);
            double change = cfg.drift + cfg.volatility * shock;
            price *= std::exp(change);
            if (price < 1.0) price = 1.0;
        }
    }

    double getPrice(const std::string& symbol) {
        auto it = currentPrices.find(symbol);
        if (it != currentPrices.end()) return it->second;
        return -1.0;
    }

    std::map<std::string, double> getAllPrices() {
        return currentPrices;
    }

    std::vector<std::string> getSymbols() {
        std::vector<std::string> symbols;
        for (auto& [s, _] : currentPrices) symbols.push_back(s);
        return symbols;
    }
};