#include "RespParser.h"
#include <sstream>

namespace RespParser {

// ─── Internal helper ───────────────────────────────────────────────────────────
// Reads one CRLF-terminated line from buf starting at pos.
// On success: returns the line content (without \r\n), advances pos past \r\n.
// On failure: returns nullopt, pos is unchanged.
static std::optional<std::string> readLine(const std::string& buf, size_t& pos) {
    size_t crlf = buf.find("\r\n", pos);
    if (crlf == std::string::npos) return std::nullopt;
    std::string line = buf.substr(pos, crlf - pos);
    pos = crlf + 2;
    return line;
}

// ─── Decoders ──────────────────────────────────────────────────────────────────

std::optional<std::string> decodeBulkString(const std::string& buf, size_t& pos) {
    // Wire format: $<length>\r\n<data>\r\n
    if (pos >= buf.size() || buf[pos] != '$') return std::nullopt;

    size_t saved_pos = pos;
    pos++; // skip '$'

    auto line = readLine(buf, pos);
    if (!line) { pos = saved_pos; return std::nullopt; }

    int len = 0;
    try {
        len = std::stoi(*line);
    } catch (...) {
        pos = saved_pos;
        return std::nullopt;
    }

    // Null bulk string ($-1\r\n) — valid RESP2, treated as empty
    if (len == -1) return std::string{};

    if (pos + static_cast<size_t>(len) + 2 > buf.size()) {
        pos = saved_pos; // Not enough data yet — caller will retry
        return std::nullopt;
    }

    if (buf.substr(pos + len, 2) != "\r\n") {
        pos = saved_pos;
        return std::nullopt;
    }

    std::string data = buf.substr(pos, len);
    pos += len + 2; // advance past data + \r\n
    return data;
}

std::optional<std::string> decodeSimpleString(const std::string& buf, size_t& pos) {
    // Wire format: +<str>\r\n
    if (pos >= buf.size() || buf[pos] != '+') return std::nullopt;

    size_t saved_pos = pos;
    pos++; // skip '+'

    auto line = readLine(buf, pos);
    if (!line) { pos = saved_pos; return std::nullopt; }

    return *line;
}

std::optional<int64_t> decodeInteger(const std::string& buf, size_t& pos) {
    // Wire format: :<number>\r\n
    if (pos >= buf.size() || buf[pos] != ':') return std::nullopt;

    size_t saved_pos = pos;
    pos++; // skip ':'

    auto line = readLine(buf, pos);
    if (!line) { pos = saved_pos; return std::nullopt; }

    try {
        return std::stoll(*line);
    } catch (...) {
        pos = saved_pos;
        return std::nullopt;
    }
}

std::optional<Command> decodeArray(const std::string& buf, size_t& pos) {
    // Wire format: *<count>\r\n<element1><element2>...
    if (pos >= buf.size() || buf[pos] != '*') return std::nullopt;

    size_t saved_pos = pos;
    pos++; // skip '*'

    auto line = readLine(buf, pos);
    if (!line) { pos = saved_pos; return std::nullopt; }

    int count = 0;
    try {
        count = std::stoi(*line);
    } catch (...) {
        pos = saved_pos;
        return std::nullopt;
    }

    Command cmd;
    cmd.reserve(count);

    for (int i = 0; i < count; ++i) {
        if (pos >= buf.size()) { pos = saved_pos; return std::nullopt; }

        // Dispatch on the type byte of each element.
        // Client commands only send bulk strings, but we're ready to extend.
        char type = buf[pos];

        if (type == '$') {
            auto elem = decodeBulkString(buf, pos);
            if (!elem) { pos = saved_pos; return std::nullopt; }
            cmd.push_back(std::move(*elem));
        } else if (type == ':') {
            auto num = decodeInteger(buf, pos);
            if (!num) { pos = saved_pos; return std::nullopt; }
            cmd.push_back(std::to_string(*num));
        } else if (type == '+') {
            auto str = decodeSimpleString(buf, pos);
            if (!str) { pos = saved_pos; return std::nullopt; }
            cmd.push_back(std::move(*str));
        } else {
            pos = saved_pos;
            return std::nullopt; // Unsupported element type
        }
    }

    return cmd;
}

// ─── Top-level entry point ─────────────────────────────────────────────────────
std::optional<Command> parseCommand(std::string& buffer) {
    if (buffer.empty()) return std::nullopt;

    size_t pos = 0;
    std::optional<Command> result;

    if (buffer[0] == '*') {
        // Standard RESP2 array from redis-cli or any proper RESP client
        result = decodeArray(buffer, pos);
    } else {
        // Inline command e.g. from telnet: "PING\r\n" or "SET foo bar\r\n"
        size_t crlf = buffer.find("\r\n", pos);
        if (crlf == std::string::npos) return std::nullopt;

        std::string line = buffer.substr(pos, crlf - pos);
        pos = crlf + 2;

        Command cmd;
        std::istringstream iss(line);
        std::string token;
        while (iss >> token) cmd.push_back(token);

        if (cmd.empty()) return std::nullopt;
        result = cmd;
    }

    if (!result) return std::nullopt;

    // Strip consumed bytes from the buffer only on full success
    buffer.erase(0, pos);
    return result;
}

// ─── Encoders ──────────────────────────────────────────────────────────────────

std::string encodeSimpleString(const std::string& str) {
    return "+" + str + "\r\n";
}

std::string encodeError(const std::string& err) {
    return "-" + err + "\r\n";
}

std::string encodeInteger(int64_t val) {
    return ":" + std::to_string(val) + "\r\n";
}

std::string encodeBulkString(const std::string& str) {
    return "$" + std::to_string(str.size()) + "\r\n" + str + "\r\n";
}

std::string encodeNull() {
    return "$-1\r\n";
}

std::string encodeArray(const std::vector<std::string>& encoded_elements) {
    std::string res = "*" + std::to_string(encoded_elements.size()) + "\r\n";
    for (const auto& el : encoded_elements) {
        res += el; // Each element must already be RESP2-encoded
    }
    return res;
}

} // namespace RespParser
