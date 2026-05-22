#pragma once
#include <string>
#include <unordered_map>

class Database {
public:
    void set(const std::string& key, const std::string& value) {
        store[key] = value;
    }

    bool get(const std::string& key, std::string& out_value) {
        auto it = store.find(key);
        if (it != store.end()) {
            out_value = it->second;
            return true;
        }
        return false;
    }

    bool del(const std::string& key) {
        return store.erase(key) > 0;
    }

    size_t size() const {
        return store.size();
    }

private:
    std::unordered_map<std::string, std::string> store;
};
