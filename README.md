# Stock Portfolio Simulator

A C++ web application for simulated and live stock trading.

## Setup

### 1. Install dependencies
```bash
curl -o libs/httplib.h https://raw.githubusercontent.com/yhirose/cpp-httplib/master/httplib.h
curl -o libs/json.hpp https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp
```

### 2. Install SQLite3 (Windows with MSYS2)
```bash
pacman -S mingw-w64-ucrt-x86_64-sqlite3
```

### 3. Build
```bash
build.bat
```

### 4. Run
```bash
stock_sim.exe
```

Open browser at http://localhost:8080

## Features
- Simulated price engine (Gaussian random walk)
- Live prices via Alpha Vantage API (free key at alphavantage.co)
- Buy / Sell stocks with virtual $100,000
- Real-time P&L tracking
- Price history charts
- Transaction history
- SQLite persistence

## Tech Stack
- C++17 backend (cpp-httplib + nlohmann/json + SQLite3)
- Plain HTML/CSS/JS frontend
- Chart.js for price charts