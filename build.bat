@echo off
setlocal

:: ─────────────────────────────────────────────────
::  Stock Portfolio Simulator — build script
::  Requires MSYS2 ucrt64 at C:\msys64\ucrt64\bin
:: ─────────────────────────────────────────────────

set MSYS2_BIN=C:\msys64\ucrt64\bin
set PATH=%MSYS2_BIN%;%PATH%

echo ============================================
echo  Stock Portfolio Simulator — Build Tool
echo ============================================

:: 1. Verify g++ is reachable
where g++ >nul 2>&1
if %errorlevel% neq 0 (
    echo [ERROR] g++ not found.
    echo.
    echo  Fix: Add C:\msys64\ucrt64\bin to the TOP of your System PATH.
    echo  Then restart this terminal and try again.
    echo.
    echo  Quick test: open a NEW terminal and run:  g++ --version
    pause
    exit /b 1
)

echo [OK] g++ found:
g++ --version | findstr /i "g++"

:: 2. Verify libs folder has required files
echo.
echo Checking libs\...

set MISSING=0
for %%F in (httplib.h json.hpp sqlite3.h sqlite3.c) do (
    if not exist "libs\%%F" (
        echo [MISSING] libs\%%F
        set MISSING=1
    ) else (
        echo [OK]      libs\%%F
    )
)

if %MISSING%==1 (
    echo.
    echo [ERROR] One or more required files are missing from libs\
    echo.
    echo  Run these commands in your project folder to download them:
    echo.
    echo  curl -L -o libs\httplib.h  https://raw.githubusercontent.com/yhirose/cpp-httplib/master/httplib.h
    echo  curl -L -o libs\json.hpp   https://raw.githubusercontent.com/nlohmann/json/develop/single_include/nlohmann/json.hpp
    echo  curl -L -o libs\sqlite3.h  https://www.sqlite.org/2024/sqlite-amalgamation-3450200.zip
    echo.
    echo  (See SETUP_GUIDE.md for full sqlite3 download instructions.)
    pause
    exit /b 1
)

:: 3. Verify frontend folder exists
if not exist "frontend\" (
    echo.
    echo [WARN] frontend\ folder not found — create it and put index.html inside.
    echo        The server will still build but won't serve the UI.
)

:: 4. Compile sqlite3 (only if sqlite3.o is missing or sqlite3.c is newer)
echo.
if not exist "libs\sqlite3.o" (
    echo Compiling libs\sqlite3.c ...
    gcc -O2 -c libs\sqlite3.c -o libs\sqlite3.o
    if %errorlevel% neq 0 (
        echo [ERROR] sqlite3.c compilation failed.
        pause
        exit /b 1
    )
    echo [OK] libs\sqlite3.o created.
) else (
    echo [OK] libs\sqlite3.o already exists ^(skipping sqlite3 recompile^).
)

:: 5. Build the main executable
echo.
echo Building stock_sim.exe ...
g++ -std=c++17 -O2 ^
    -DCPPHTTPLIB_OPENSSL_SUPPORT ^
    -o stock_sim.exe main.cpp ^
    libs\sqlite3.o ^
    -lws2_32 -lcrypt32 -lssl -lcrypto ^
    -pthread

if %errorlevel% == 0 (
    echo.
    echo ============================================
    echo  Build SUCCESSFUL!
    echo  Run:  stock_sim.exe
    echo  Then open:  http://localhost:8080
    echo ============================================
) else (
    echo.
    echo [ERROR] Build failed. Common causes:
    echo   - Missing -lssl / -lcrypto:  pacman -S mingw-w64-ucrt-x86_64-openssl
    echo   - Missing headers in libs\
    echo   - C++17 syntax error in your source
)

endlocal
pause