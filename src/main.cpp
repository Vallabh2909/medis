#include "server/Server.h"
#include "utils/Logger.h"

int main() {
    uint16_t port = 6379; // Default Redis port
    LOG_INFO("Starting Medis on port " << port);
    
    Server server(port);
    server.start();

    return 0;
}
