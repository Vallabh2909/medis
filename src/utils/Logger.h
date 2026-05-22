#pragma once
#include <iostream>
#include <chrono>
#include <ctime>

inline std::string currentTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char buf[20];
    std::strftime(buf, sizeof(buf), "%H:%M:%S", std::localtime(&t));
    return buf;
}

#define LOG_INFO(msg)  std::cout << "[" << currentTimestamp() << "] [INFO]  " << msg << std::endl
#define LOG_ERROR(msg) std::cerr << "[" << currentTimestamp() << "] [ERROR] " << msg << std::endl
