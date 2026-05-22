#pragma once

#include <string>
#include <unordered_map>
#include <sys/epoll.h>
#include <chrono>
#include "Connection.h"
#include "../core/Database.h"
#include "../core/CommandHandler.h"

class Server {
public:
    Server(uint16_t port);
    ~Server();

    void start();

private:
    uint16_t port;
    int server_fd;
    int epoll_fd;
    bool is_running;

    // Mapping socket FDs to their corresponding Connection state
    std::unordered_map<int, Connection> connections;

    Database       db;
    CommandHandler handler;  // takes db by reference

    std::chrono::steady_clock::time_point start_time;
    uint64_t total_connections = 0;
    uint64_t total_commands    = 0;
    std::string os_info;         // computed once at startup

    void setupServerSocket();
    void processCommands(Connection& conn);
    void setNonBlocking(int fd);
    void handleNewConnection();
    void handleClientEvent(int client_fd, uint32_t events);

    void readFromClient(int client_fd);
    void writeToClient(int client_fd);
    void closeConnection(int client_fd);
};
