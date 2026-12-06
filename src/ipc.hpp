#pragma once

// Servidor IPC mínimo sobre Unix Domain Socket, protocolo por línea en JSON.
// Se usa desde el proceso principal de Muonic.js antes del fork() de Gecko.

#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

class IpcServer {
public:
    using Handler = std::function<std::string(const std::string&)>;

    explicit IpcServer(std::string path) : path_(std::move(path)) {}

    ~IpcServer() { stop(); }

    IpcServer(const IpcServer&) = delete;
    IpcServer& operator=(const IpcServer&) = delete;

    const std::string& path() const { return path_; }

    void setHandler(const std::string& channel, Handler handler) {
        std::lock_guard<std::mutex> lock(handlersMutex_);
        handlers_[channel] = std::move(handler);
    }

    void start() {
        if (running_.exchange(true)) return;
        thread_ = std::thread([this]() { run(); });
    }

    void stop() {
        if (!running_.exchange(false)) return;
        if (thread_.joinable()) thread_.join();
        {
            std::lock_guard<std::mutex> lock(clientsMutex_);
            for (auto& client : clients_) {
                if (client.joinable()) client.join();
            }
            clients_.clear();
        }
        if (serverFd_ >= 0) {
            close(serverFd_);
            serverFd_ = -1;
        }
        ::unlink(path_.c_str());
    }

    static std::string escape(const std::string& value) {
        std::string out;
        out.reserve(value.size() + 8);
        for (unsigned char c : value) {
            switch (c) {
                case '"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                default:
                    if (c < 0x20) {
                        static const char* hex = "0123456789abcdef";
                        out += "\\u00";
                        out += hex[(c >> 4) & 0xF];
                        out += hex[c & 0xF];
                    } else {
                        out += static_cast<char>(c);
                    }
            }
        }
        return out;
    }

private:
    void run() {
        serverFd_ = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (serverFd_ < 0) {
            running_ = false;
            return;
        }

        ::unlink(path_.c_str());

        struct sockaddr_un addr {};
        addr.sun_family = AF_UNIX;
        std::strncpy(addr.sun_path, path_.c_str(), sizeof(addr.sun_path) - 1);
        const socklen_t addrLen =
            static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path) +
                                  std::strlen(addr.sun_path) + 1);

        if (::bind(serverFd_, reinterpret_cast<struct sockaddr*>(&addr), addrLen) < 0 ||
            ::listen(serverFd_, 16) < 0) {
            ::close(serverFd_);
            serverFd_ = -1;
            running_ = false;
            return;
        }

        while (running_.load()) {
            struct pollfd pfd { serverFd_, POLLIN, 0 };
            const int rc = ::poll(&pfd, 1, 100);
            if (rc <= 0) continue;
            const int client = ::accept(serverFd_, nullptr, nullptr);
            if (client >= 0) {
                std::lock_guard<std::mutex> lock(clientsMutex_);
                clients_.emplace_back([this, client]() {
                    handleClient(client);
                    ::close(client);
                });
            }
        }
    }

    void handleClient(int fd) {
        std::string buffer;
        char chunk[4096];
        while (running_.load()) {
            struct pollfd pfd { fd, POLLIN, 0 };
            const int rc = ::poll(&pfd, 1, 100);
            if (rc == 0) continue;
            if (rc < 0) break;

            const ssize_t n = ::recv(fd, chunk, sizeof(chunk), 0);
            if (n <= 0) break;
            buffer.append(chunk, static_cast<size_t>(n));

            size_t newline;
            while ((newline = buffer.find('\n')) != std::string::npos) {
                const std::string line = buffer.substr(0, newline);
                buffer.erase(0, newline + 1);
                if (!line.empty()) sendAll(fd, process(line));
            }
        }
    }

    void sendAll(int fd, const std::string& payload) {
        size_t sent = 0;
        while (sent < payload.size()) {
            const ssize_t n = ::send(fd, payload.data() + sent,
                                     payload.size() - sent, MSG_NOSIGNAL);
            if (n <= 0) break;
            sent += static_cast<size_t>(n);
        }
    }

    std::string process(const std::string& line) {
        long id = 0;
        std::string channel;
        std::string data;
        if (!parseRequest(line, id, channel, data)) {
            return makeResponse(0, false, "invalid JSON request");
        }

        Handler handler;
        {
            std::lock_guard<std::mutex> lock(handlersMutex_);
            const auto it = handlers_.find(channel);
            if (it == handlers_.end()) {
                return makeResponse(id, false, "unknown channel: " + channel);
            }
            handler = it->second;
        }

        try {
            return makeResponse(id, true, handler(data));
        } catch (const std::exception& e) {
            return makeResponse(id, false, e.what());
        } catch (...) {
            return makeResponse(id, false, "unknown handler error");
        }
    }

    static std::string makeResponse(long id, bool ok, const std::string& value) {
        std::string out = "{\"id\":";
        out += std::to_string(id);
        out += ",\"ok\":";
        out += ok ? "true" : "false";
        out += ",\"";
        out += ok ? "result" : "error";
        out += "\":\"";
        out += escape(value);
        out += "\"}\n";
        return out;
    }

    static void skipWhitespace(const std::string& s, size_t& i) {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    }

    static bool parseString(const std::string& s, size_t& i, std::string& out) {
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        out.clear();
        while (i < s.size()) {
            const char c = s[i++];
            if (c == '"') return true;
            if (c != '\\') {
                out += c;
                continue;
            }
            if (i >= s.size()) return false;
            const char e = s[i++];
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    // Los objetos que llegan como JSON ya vienen escapados desde
                    // JS; conservamos el código tal cual para no perder datos.
                    if (i + 4 > s.size()) return false;
                    out += "\\u";
                    out.append(s, i, 4);
                    i += 4;
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    static bool parseNumber(const std::string& s, size_t& i, long& out) {
        const size_t start = i;
        if (i < s.size() && (s[i] == '-' || s[i] == '+')) ++i;
        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
        if (i == start) return false;
        try {
            out = std::stol(s.substr(start, i - start));
        } catch (...) {
            return false;
        }
        return true;
    }

    static void skipValue(const std::string& s, size_t& i) {
        skipWhitespace(s, i);
        if (i >= s.size()) return;
        if (s[i] == '"') {
            std::string ignored;
            parseString(s, i, ignored);
            return;
        }
        int depth = 0;
        while (i < s.size()) {
            const char c = s[i];
            if (c == '"') {
                std::string ignored;
                parseString(s, i, ignored);
                continue;
            }
            if (c == '{' || c == '[') ++depth;
            if (c == '}' || c == ']') {
                if (depth == 0) return;
                --depth;
                ++i;
                if (depth == 0) return;
                continue;
            }
            if (depth == 0 && (c == ',' || c == '}')) return;
            ++i;
        }
    }

    static bool parseRequest(const std::string& s, long& id,
                             std::string& channel, std::string& data) {
        size_t i = 0;
        skipWhitespace(s, i);
        if (i >= s.size() || s[i] != '{') return false;
        ++i;

        while (i < s.size()) {
            skipWhitespace(s, i);
            if (i < s.size() && s[i] == '}') return true;

            std::string key;
            if (!parseString(s, i, key)) return false;
            skipWhitespace(s, i);
            if (i >= s.size() || s[i] != ':') return false;
            ++i;
            skipWhitespace(s, i);

            if (key == "id") {
                if (!parseNumber(s, i, id)) return false;
            } else if (key == "channel") {
                if (!parseString(s, i, channel)) return false;
            } else if (key == "data") {
                if (!parseString(s, i, data)) return false;
            } else {
                skipValue(s, i);
            }

            skipWhitespace(s, i);
            if (i < s.size() && s[i] == ',') {
                ++i;
                continue;
            }
            if (i < s.size() && s[i] == '}') return true;
            return false;
        }
        return false;
    }

    std::string path_;
    std::atomic<bool> running_ { false };
    std::thread thread_;
    int serverFd_ = -1;
    std::unordered_map<std::string, Handler> handlers_;
    std::mutex handlersMutex_;
    std::vector<std::thread> clients_;
    std::mutex clientsMutex_;
};
