#pragma once
#include <string>
#include <vector>
#include <optional>
#include <cstdint>

namespace RespParser {

    using Command = std::vector<std::string>;

    // ─── Decoders ──────────────────────────────────────────────────────────────
    // Each decoder takes the buffer and a pos cursor by reference.
    // On success : returns the decoded value, pos is advanced past the token.
    // On failure : returns std::nullopt, pos is NOT modified (safe to retry).

    std::optional<std::string> decodeBulkString(const std::string& buf, size_t& pos);
    std::optional<std::string> decodeSimpleString(const std::string& buf, size_t& pos);
    std::optional<int64_t>     decodeInteger(const std::string& buf, size_t& pos);

    // Calls decodeBulkString internally for each element
    std::optional<Command>     decodeArray(const std::string& buf, size_t& pos);

    // Top-level entry point.
    // Dispatches to decodeArray (for '*') or inline parser (for telnet-style input).
    // On success, consumed bytes are erased from buffer.
    std::optional<Command> parseCommand(std::string& buffer);

    // ─── Encoders ──────────────────────────────────────────────────────────────
    std::string encodeSimpleString(const std::string& str);
    std::string encodeError(const std::string& err);
    std::string encodeInteger(int64_t val);
    std::string encodeBulkString(const std::string& str);
    std::string encodeNull();

    // NOTE: elements must be already RESP2-encoded (e.g. via encodeBulkString)
    std::string encodeArray(const std::vector<std::string>& encoded_elements);

} // namespace RespParser
