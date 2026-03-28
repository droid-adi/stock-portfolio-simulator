# Stock Portfolio Simulator

A self-contained stock trading simulator built in C++ with a live web interface. Trade stocks with virtual money, watch prices move in real time, and switch between simulated and live market data — all running locally on your machine.

---

## What It Does

- **Virtual trading** — start with $100,000 in paper money and buy/sell stocks
- **Simulated prices** — a Gaussian random walk engine generates realistic price movements for 8 stocks (AAPL, TSLA, GOOGL, MSFT, AMZN, NVDA, META, NFLX)
- **Live prices** — toggle to real market data via Alpha Vantage API (free key)
- **P&L tracking** — see unrealized gains/losses on every position in real time
- **Price charts** — line chart showing historical price movement per stock
- **Transaction history** — full log of every buy and sell
- **Persistent storage** — all data saved in a local SQLite database

---

## Tech Stack

| Layer | Technology |
|---|---|
| Backend | C++17 with [cpp-httplib](https://github.com/yhirose/cpp-httplib) |
| Data | [nlohmann/json](https://github.com/nlohmann/json) for JSON parsing |
| Database | SQLite3 (bundled as single-file amalgamation) |
| Frontend | Plain HTML + CSS + JavaScript |
| Charts | Chart.js (loaded from CDN) |
| Live Data | Alpha Vantage REST API (free tier) |

---

## Project Structure

```
stock-portfolio-simulator/
├── main.cpp              ← HTTP server + all API routes
├── db.h                  ← SQLite wrapper + schema
├── simulator.h           ← Price simulation engine (Gaussian random walk)
├── portfolio.h           ← Buy/sell logic + P&L calculation
├── build.bat             ← Windows build script
├── .gitignore
├── frontend/
│   └── index.html        ← Full single-page web app
└── libs/
    ├── httplib.h         ← cpp-httplib (download separately)
    ├── json.hpp          ← nlohmann/json (download separately)
    ├── sqlite3.h         ← SQLite3 header (download separately)
    └── sqlite3.c         ← SQLite3 source (download separately)
```

---

## Setup (Windows)

### Prerequisites

- [MSYS2](https://www.msys2.org/) installed at `C:\msys64`
- [VS Code](https://code.visualstudio.com/) with C/C++ extension
- [Git](https://git-scm.com/)

### 1. Install the compiler and dependencies

Open the **MSYS2 terminal** and run:

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc
pacman -S mingw-w64-ucrt-x86_64-sqlite3
```

### 2. Add MSYS2 to PATH

- Press `Windows key` → search **"Environment Variables"**
- Click **"Edit the system environment variables"** → **"Environment Variables"**
- Under **System variables**, find `Path` → click **Edit** → click **New**
- Add `C:\msys64\ucrt64\bin` and move it to the **top** of the list
- Click OK on all windows, then **restart VS Code**

### 3. Verify the compiler works

Open the VS Code terminal (`Ctrl + ~`) and run:

```bash
g++ --version
```

You should see version 13 or 14. If not, make sure step 2 was done correctly and VS Code was fully restarted.

### 4. Download the header libraries

Run these in the VS Code terminal inside your project folder:

```bash
curl -o libs/httplib.h https://raw.githubusercontent.com/yhirose/cpp-httplib/master/httplib.h
curl -o libs/json.hpp https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp
curl -o libs/sqlite3.h https://raw.githubusercontent.com/azadkuh/sqlite-amalgamation/master/sqlite3.h
curl -o libs/sqlite3.c https://raw.githubusercontent.com/azadkuh/sqlite-amalgamation/master/sqlite3.c
```

### 5. Build

```bash
build.bat
```

The build script compiles SQLite3 as C first, then links everything:

```bat
gcc -c libs/sqlite3.c -o libs/sqlite3.o
g++ -std=c++17 -O2 -o stock_sim.exe main.cpp libs/sqlite3.o -lws2_32 -pthread
```

You should see: `Build successful! Run stock_sim.exe to start.`

### 6. Run

```bash
.\stock_sim.exe
```

Then open your browser and go to:

```
http://localhost:8080
```

---

## API Endpoints

| Method | Route | Description |
|---|---|---|
| `GET` | `/api/prices` | Current prices for all stocks |
| `GET` | `/api/portfolio` | Cash balance, holdings, and total value |
| `POST` | `/api/trade` | Execute a buy or sell order |
| `GET` | `/api/history?symbol=AAPL` | Price history for a stock |
| `GET` | `/api/transactions` | Last 50 transactions |
| `POST` | `/api/config` | Set API key and toggle live mode |
| `GET` | `/api/status` | Current mode (simulated or live) |

### Trade request body

```json
{
  "symbol": "AAPL",
  "type": "BUY",
  "quantity": 5
}
```

---

## Live Data (Alpha Vantage)

1. Sign up for a free API key at [alphavantage.co](https://www.alphavantage.co/support/#api-key)
2. In the app, toggle the **Sim → Live** switch in the top right
3. Enter your API key when prompted
4. Prices will now be fetched from the real market (15-min delayed on free tier)

Free tier limits: **25 requests per day** — enough for active use during a session.

To switch back to simulation, just toggle the switch off.

---

## How the Price Simulator Works

Each stock has a configured base price, volatility, and drift. Every 5 seconds the engine applies a **Geometric Brownian Motion** update:

```
price = price × exp(drift + volatility × random_shock)
```

Where `random_shock` is sampled from a standard normal distribution. This produces realistic price paths — NVDA moves wildly, bond-like stocks stay calm. Price history is written to SQLite so the chart always has data from the moment you start.

---

## GitHub

```bash
# First time setup
git init
git remote add origin https://github.com/YOUR_USERNAME/stock-portfolio-simulator.git
git branch -M main

# Every time you make changes
git add .
git commit -m "describe what you changed"
git push
```

---

## Notes

- The server must stay running in the terminal while you use the app — closing the terminal stops the server
- `portfolio.db` is created automatically on first run — delete it to reset all data to $100,000
- The `.gitignore` already excludes the compiled `.exe` and the database file
- Live mode only fetches prices when you make a request — it does not poll continuously, keeping API usage low
