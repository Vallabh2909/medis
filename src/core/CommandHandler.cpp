#include "CommandHandler.h"
#include "../protocol/RespParser.h"
#include <sstream>
#include <cctype>
#include <algorithm>

CommandHandler::CommandHandler(Database& db) : db(db) {}

std::string CommandHandler::handle(const std::vector<std::string>& cmd, const ServerStats& stats) {
    if (cmd.empty()) return RespParser::encodeError("ERR empty command");

    // Normalize command name to uppercase for case-insensitive dispatch
    std::string name = cmd[0];
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);

    if      (name == "PING") return handlePing(cmd);
    else if (name == "ECHO") return handleEcho(cmd);
    else if (name == "SET")  return handleSet(cmd);
    else if (name == "GET")  return handleGet(cmd);
    else if (name == "DEL")  return handleDel(cmd);
    else if (name == "INFO") return handleInfo(cmd, stats);

    return RespParser::encodeError("ERR unknown command '" + cmd[0] + "'");
}

// ─── Command Handlers ──────────────────────────────────────────────────────────

std::string CommandHandler::handlePing(const std::vector<std::string>& cmd) {
    if (cmd.size() > 1) {
        return RespParser::encodeBulkString(cmd[1]);
    }
    return RespParser::encodeSimpleString("PONG");
}

std::string CommandHandler::handleEcho(const std::vector<std::string>& cmd) {
    if (cmd.size() < 2) {
        return RespParser::encodeError("ERR wrong number of arguments for 'echo' command");
    }
    return RespParser::encodeBulkString(cmd[1]);
}

std::string CommandHandler::handleSet(const std::vector<std::string>& cmd) {
    if (cmd.size() != 3) {
        return RespParser::encodeError("ERR wrong number of arguments for 'set' command");
    }
    db.set(cmd[1], cmd[2]);
    return RespParser::encodeSimpleString("OK");
}

std::string CommandHandler::handleGet(const std::vector<std::string>& cmd) {
    if (cmd.size() != 2) {
        return RespParser::encodeError("ERR wrong number of arguments for 'get' command");
    }
    std::string val;
    if (db.get(cmd[1], val)) {
        return RespParser::encodeBulkString(val);
    }
    return RespParser::encodeNull();
}

std::string CommandHandler::handleDel(const std::vector<std::string>& cmd) {
    if (cmd.size() < 2) {
        return RespParser::encodeError("ERR wrong number of arguments for 'del' command");
    }
    int deleted = 0;
    for (size_t i = 1; i < cmd.size(); ++i) {
        if (db.del(cmd[i])) ++deleted;
    }
    return RespParser::encodeInteger(deleted);
}

std::string CommandHandler::handleInfo(const std::vector<std::string>& cmd,
                                       const ServerStats& stats) {
    std::string section = (cmd.size() > 1) ? cmd[1] : "all";
    std::transform(section.begin(), section.end(), section.begin(), ::tolower);

    std::ostringstream info;

    auto emit_server = [&]() {
        info << "# Server\r\n"
             << "redis_version:7.0.0\r\n"
             << "redis_mode:standalone\r\n"
             << "os:" << stats.os_info << "\r\n"
             << "arch_bits:64\r\n"
             << "multiplexing_api:epoll\r\n"
             << "tcp_port:" << stats.port << "\r\n"
             << "uptime_in_seconds:" << stats.uptime_secs << "\r\n"
             << "uptime_in_days:" << stats.uptime_secs / 86400 << "\r\n"
             << "hz:10\r\n"
             << "executable:medis-server\r\n";
    };

    auto emit_clients = [&]() {
        info << "# Clients\r\n"
             << "connected_clients:" << stats.connected_clients << "\r\n"
             << "maxclients:10000\r\n"
             << "total_connections_received:" << stats.total_connections << "\r\n";
    };

    auto emit_memory = [&]() {
        info << "# Memory\r\n"
             << "used_memory:0\r\n"
             << "used_memory_human:0B\r\n"
             << "maxmemory:0\r\n"
             << "maxmemory_human:0B\r\n"
             << "maxmemory_policy:noeviction\r\n";
    };

    auto emit_stats = [&]() {
        info << "# Stats\r\n"
             << "total_commands_processed:" << stats.total_commands << "\r\n"
             << "keyspace_hits:0\r\n"
             << "keyspace_misses:0\r\n"
             << "expired_keys:0\r\n"
             << "evicted_keys:0\r\n";
    };

    auto emit_replication = [&]() {
        info << "# Replication\r\n"
             << "role:master\r\n"
             << "connected_slaves:0\r\n"
             << "master_replid:0000000000000000000000000000000000000000\r\n"
             << "master_repl_offset:0\r\n"
             << "repl_backlog_active:0\r\n";
    };

    auto emit_persistence = [&]() {
        info << "# Persistence\r\n"
             << "loading:0\r\n"
             << "rdb_changes_since_last_save:0\r\n"
             << "rdb_bgsave_in_progress:0\r\n"
             << "aof_enabled:0\r\n";
    };

    auto emit_keyspace = [&]() {
        info << "# Keyspace\r\n";
        if (db.size() > 0) {
            info << "db0:keys=" << db.size() << ",expires=0,avg_ttl=0\r\n";
        }
    };

    if      (section == "server")      emit_server();
    else if (section == "clients")     emit_clients();
    else if (section == "memory")      emit_memory();
    else if (section == "stats")       emit_stats();
    else if (section == "replication") emit_replication();
    else if (section == "persistence") emit_persistence();
    else if (section == "keyspace")    emit_keyspace();
    else {
        // "all" or any unknown section — emit everything
        emit_server();      info << "\r\n";
        emit_clients();     info << "\r\n";
        emit_memory();      info << "\r\n";
        emit_stats();       info << "\r\n";
        emit_replication(); info << "\r\n";
        emit_persistence(); info << "\r\n";
        emit_keyspace();
    }

    return RespParser::encodeBulkString(info.str());
}
