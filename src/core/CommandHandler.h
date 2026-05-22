#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include "Database.h"

// Snapshot of server-level stats needed by certain commands (e.g. INFO).
// Server fills this and passes it into every handle() call.
struct ServerStats {
    uint16_t port;
    uint64_t uptime_secs;
    uint64_t total_connections;
    uint64_t total_commands;
    size_t   connected_clients;
    std::string os_info;
};

class CommandHandler {
public:
    explicit CommandHandler(Database& db);

    // Returns an already RESP2-encoded response string ready to write to the socket.
    std::string handle(const std::vector<std::string>& cmd, const ServerStats& stats);

private:
    Database& db;

    std::string handlePing(const std::vector<std::string>& cmd);
    std::string handleEcho(const std::vector<std::string>& cmd);
    std::string handleSet(const std::vector<std::string>& cmd);
    std::string handleGet(const std::vector<std::string>& cmd);
    std::string handleDel(const std::vector<std::string>& cmd);
    std::string handleInfo(const std::vector<std::string>& cmd, const ServerStats& stats);
};
