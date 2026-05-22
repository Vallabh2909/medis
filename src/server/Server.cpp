#include "Server.h"
#include "../utils/Logger.h"
#include "../protocol/RespParser.h"
#include <iostream>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <cstring>
#include <sys/utsname.h>

constexpr int MAX_EVENTS = 1024;
constexpr int BUFFER_SIZE = 4096;

Server::Server(uint16_t port)
    : port(port), server_fd(-1), epoll_fd(-1), is_running(false),
      handler(db)   // CommandHandler holds a reference to db
{
    start_time = std::chrono::steady_clock::now();

    // Compute OS string once at startup
    struct utsname uts{};
    uname(&uts);
    os_info = std::string(uts.sysname) + " " + uts.release + " " + uts.machine;
    setupServerSocket();
    
    epoll_fd = epoll_create1(0);
    if (epoll_fd == -1) {
        LOG_ERROR("Failed to create epoll file descriptor");
        exit(EXIT_FAILURE);
    }

    struct epoll_event event{};
    event.events = EPOLLIN; // Level triggered by default
    event.data.fd = server_fd;

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) == -1) {
        LOG_ERROR("Failed to add server socket to epoll");
        exit(EXIT_FAILURE);
    }
}

Server::~Server() {
    if (server_fd != -1) close(server_fd);
    if (epoll_fd != -1) close(epoll_fd);
    for (auto& [fd, conn] : connections) {
        close(fd);
    }
}

void Server::setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        LOG_ERROR("fcntl F_GETFL failed");
        return;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        LOG_ERROR("fcntl F_SETFL failed");
    }
}

void Server::setupServerSocket() {
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        LOG_ERROR("Failed to create socket");
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        LOG_ERROR("setsockopt failed");
        exit(EXIT_FAILURE);
    }

    setNonBlocking(server_fd);

    struct sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) == -1) {
        LOG_ERROR("Bind failed");
        exit(EXIT_FAILURE);
    }

    if (listen(server_fd, SOMAXCONN) == -1) {
        LOG_ERROR("Listen failed");
        exit(EXIT_FAILURE);
    }

    LOG_INFO("Server listening on port " << port);
}

void Server::start() {
    is_running = true;
    struct epoll_event events[MAX_EVENTS];

    LOG_INFO("Starting epoll event loop");
    while (is_running) {
        int num_events = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (num_events == -1) {
            LOG_ERROR("epoll_wait failed");
            break;
        }

        for (int i = 0; i < num_events; ++i) {
            int fd = events[i].data.fd;
            uint32_t event_types = events[i].events;

            if (fd == server_fd) {
                handleNewConnection();
            } else {
                handleClientEvent(fd, event_types);
            }
        }
    }
}

void Server::handleNewConnection() {
    struct sockaddr_in client_addr{};
    socklen_t client_addr_len = sizeof(client_addr);

    while (true) {
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &client_addr_len);
        if (client_fd == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // Processed all incoming connections in this batch
                break;
            } else {
                LOG_ERROR("Accept failed");
                break;
            }
        }

        setNonBlocking(client_fd);

        struct epoll_event event{};
        // EPOLLRDHUP: detect peer half-close (client shut down writing)
        event.events = EPOLLIN | EPOLLRDHUP;
        event.data.fd = client_fd;

        if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1) {
            LOG_ERROR("Failed to add client to epoll");
            close(client_fd);
            continue;
        }

        // Add connection to hashmap state manager
        Connection conn;
        conn.fd = client_fd;
        connections[client_fd] = conn;
        ++total_connections;

        LOG_INFO("Accepted new connection: FD " << client_fd);
    }
}

void Server::handleClientEvent(int client_fd, uint32_t events) {
    if (events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
        LOG_INFO("Client disconnected or error: FD " << client_fd);
        closeConnection(client_fd);
        return;
    }

    if (events & EPOLLIN) {
        readFromClient(client_fd);
    }

    // Guard against UAF: readFromClient may have closed the connection.
    // Check the closed flag before attempting a write on the same FD.
    auto it = connections.find(client_fd);
    if (it != connections.end() && !it->second.closed && (events & EPOLLOUT)) {
        writeToClient(client_fd);
    }
}

void Server::readFromClient(int client_fd) {
    auto it = connections.find(client_fd);
    if (it == connections.end()) return;
    Connection& conn = it->second;

    char buffer[BUFFER_SIZE];

    // Drain the entire kernel receive buffer in a loop.
    // A single read() may not fetch all pending data on a non-blocking socket.
    while (true) {
        ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer));

        if (bytes_read > 0) {
            conn.read_buffer.append(buffer, bytes_read);
        } else if (bytes_read == 0) {
            LOG_INFO("Client gracefully closed connection: FD " << client_fd);
            closeConnection(client_fd);
            return;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // Kernel buffer fully drained — process whatever we have
                break;
            }
            LOG_ERROR("Read error on FD " << client_fd << ": " << strerror(errno));
            closeConnection(client_fd);
            return;
        }
    }

    processCommands(conn);
}

void Server::writeToClient(int client_fd) {
    auto it = connections.find(client_fd);
    if (it == connections.end()) return;
    Connection& conn = it->second;

    if (conn.write_buffer.empty()) {
        conn.state = ConnectionState::REQ_READ;
        struct epoll_event event{};
        event.events = EPOLLIN;
        event.data.fd = client_fd;
        epoll_ctl(epoll_fd, EPOLL_CTL_MOD, client_fd, &event);
        return;
    }

    ssize_t bytes_written = write(client_fd, conn.write_buffer.c_str(), conn.write_buffer.size());
    if (bytes_written > 0) {
        conn.write_buffer.erase(0, bytes_written);
        
        if (conn.write_buffer.empty()) {
            conn.state = ConnectionState::REQ_READ;
            // NOTE: do NOT clear read_buffer here — client may have already
            // sent the next pipelined command while we were writing.
            
            struct epoll_event event{};
            event.events = EPOLLIN | EPOLLRDHUP;
            event.data.fd = client_fd;
            epoll_ctl(epoll_fd, EPOLL_CTL_MOD, client_fd, &event);
        }
    } else {
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            LOG_ERROR("Write error on FD " << client_fd);
            closeConnection(client_fd);
        }
    }
}

void Server::processCommands(Connection& conn) {
    while (true) {
        auto cmd_opt = RespParser::parseCommand(conn.read_buffer);
        if (!cmd_opt) break;

        auto& cmd = *cmd_opt;
        if (cmd.empty()) continue;

        ++total_commands;

        // Build a stats snapshot for commands like INFO that need server context
        ServerStats stats;
        stats.port               = port;
        stats.uptime_secs        = std::chrono::duration_cast<std::chrono::seconds>(
                                       std::chrono::steady_clock::now() - start_time).count();
        stats.total_connections  = total_connections;
        stats.total_commands     = total_commands;
        stats.connected_clients  = connections.size();
        stats.os_info            = os_info;

        conn.write_buffer += handler.handle(cmd, stats);
    }

    if (!conn.write_buffer.empty()) {
        conn.state = ConnectionState::RES_WRITE;
        struct epoll_event event{};
        event.events = EPOLLIN | EPOLLOUT;
        event.data.fd = conn.fd;
        epoll_ctl(epoll_fd, EPOLL_CTL_MOD, conn.fd, &event);
    }
}

void Server::closeConnection(int client_fd) {
    auto it = connections.find(client_fd);
    if (it != connections.end()) {
        it->second.closed = true;
    }
    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, client_fd, nullptr);
    close(client_fd);
    connections.erase(client_fd);
}
