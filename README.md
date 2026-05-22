# Medis

<div align="center">

**A high-performance, event-driven Redis clone built from scratch in modern C++17.**

![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)
![Platform](https://img.shields.io/badge/platform-Linux-lightgrey.svg)
![License](https://img.shields.io/badge/license-MIT-green.svg)
![Build](https://img.shields.io/badge/build-Makefile-orange.svg)

</div>

---

## 📌 Overview

Medis is a lightweight in-memory key-value store built from the ground up in modern **C++17**, inspired by Redis. It was built primarily as a deep-dive learning project into the internals of high-performance network servers and in-memory databases.

Unlike Redis (written in C), Medis uses **C++17** features and the STL — giving safer abstractions, RAII-based resource management, and `std::optional` for clean error handling throughout the codebase.

---

## 🚀 Features

| Feature | Status |
|---|---|
| Event-driven I/O with `epoll` | ✅ Implemented |
| Non-blocking TCP server on port `6379` | ✅ Implemented |
| Connection state machine (per-client) | ✅ Implemented |
| RESP2 protocol encoder & decoder | ✅ Implemented |
| In-memory key-value store (`std::unordered_map`) | ✅ Implemented |
| `PING`, `ECHO`, `SET`, `GET`, `DEL` commands | ✅ Implemented |
| `INFO` command (library compatibility) | ✅ Implemented |
| `redis-cli` compatible | ✅ Verified |
| Append-Only File (AOF) persistence | 🔜 Planned |
| Key expiry (`EXPIRE`, `TTL`) | 🔜 Planned |

---

## 📁 Repository Structure

```text
medis/
├── Makefile                    # Build system
├── README.md
├── src/
│   ├── main.cpp                # Entry point — instantiates and starts Server
│   ├── server/
│   │   ├── Server.h/.cpp       # epoll event loop, TCP socket, connection lifecycle
│   │   └── Connection.h        # Per-client connection state + read/write buffers
│   ├── core/
│   │   ├── Database.h          # Key-value store (std::unordered_map wrapper)
│   │   ├── CommandHandler.h    # Command dispatch table + ServerStats struct
│   │   └── CommandHandler.cpp  # PING, ECHO, SET, GET, DEL, INFO implementations
│   ├── protocol/
│   │   ├── RespParser.h        # RESP2 decoder + encoder declarations
│   │   └── RespParser.cpp      # Composable decoders: decodeBulkString, decodeArray…
│   └── utils/
│       └── Logger.h            # Timestamped LOG_INFO / LOG_ERROR macros
└── client/
    ├── index.ts                # Express + ioredis test client
    └── package.json
```

---

## 🏗️ Architecture

```
                    TCP Client (redis-cli / ioredis)
                              │
                    ┌─────────▼──────────┐
                    │  Server (epoll)    │  ← non-blocking I/O, connection map
                    │  Connection State  │  ← read/write buffers per FD
                    └─────────┬──────────┘
                              │ raw bytes
                    ┌─────────▼──────────┐
                    │   RespParser       │  ← decodeArray → decodeBulkString
                    │   (RESP2 codec)    │  ← encodeSimpleString, encodeBulkString…
                    └─────────┬──────────┘
                              │ Command (vector<string>)
                    ┌─────────▼──────────┐
                    │  CommandHandler    │  ← dispatch: PING / SET / GET / DEL / INFO
                    └─────────┬──────────┘
                              │
                    ┌─────────▼──────────┐
                    │    Database        │  ← std::unordered_map<string, string>
                    └────────────────────┘
```

---

## 🛠️ Building

### Prerequisites

- **Linux** (uses `epoll`, which is Linux-specific)
- **GCC or Clang** with C++17 support (`g++ --version` should be ≥ 7)
- **GNU Make**

### Build Commands

```bash
# Release build (optimized)
make

# Debug build (with -g and -O0)
make debug

# Build and immediately run the server
make run

# Wipe the build directory
make clean
```

The binary is output to `build/medis-server`.

---

## 🏃 Running

```bash
./build/medis-server
```

Medis listens on `127.0.0.1:6379` by default (the standard Redis port).

---

## 🧪 Testing with redis-cli

Since Medis speaks RESP2, you can use the standard `redis-cli` to interact with it:

```bash
$ redis-cli

127.0.0.1:6379> PING
PONG

127.0.0.1:6379> SET name "Medis"
OK

127.0.0.1:6379> GET name
"Medis"

127.0.0.1:6379> DEL name
(integer) 1

127.0.0.1:6379> GET name
(nil)

127.0.0.1:6379> INFO server
# Server
redis_version:7.0.0
...
```

---

## 🌐 Express Test Client

A minimal **Express + ioredis** client lives in `client/` for testing Medis via HTTP. It uses the `ioredis` library — a production-grade Redis client — to prove RESP2 compatibility.

```bash
cd client
bun install
bun run dev
```

### API Routes

| Method | Route | Description |
|---|---|---|
| `GET` | `/ping` | Sends `PING` to Medis |
| `POST` | `/set` | `{ "key": "foo", "value": "bar" }` |
| `GET` | `/get/:key` | Fetches a key |
| `DELETE` | `/del/:key` | Deletes a key |

---

## 🔜 Roadmap

- [ ] **AOF Persistence** — append every write command to a log file, replay on startup
- [ ] **Key expiry** — `SET key val EX <seconds>`, `EXPIRE`, `TTL`
- [ ] **More commands** — `EXISTS`, `INCR`/`DECR`, `MGET`/`MSET`, `APPEND`
- [ ] **COMMAND** — introspection command expected by some Redis clients on connect

---

## 📜 License

This project is licensed under the **MIT License** — see [LICENSE](LICENSE) for details.
