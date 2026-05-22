#pragma once
#include <string>

enum class ConnectionState {
    REQ_READ,
    RES_WRITE
};

struct Connection {
    int fd = -1;
    ConnectionState state = ConnectionState::REQ_READ;
    bool closed = false;    // Set to true before erasing from the map
    std::string read_buffer;
    std::string write_buffer;
};
