#include "http_server.h"

#include <cstring>
#include <iostream>
#include <sstream>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace thermokernel {

HttpServer::HttpServer(const std::string& bind_addr, int port, RequestHandler handler)
    : bind_addr_(bind_addr.empty() ? "127.0.0.1" : bind_addr), port_(port), handler_(handler) {}

HttpServer::~HttpServer() { stop(); }

bool HttpServer::start() {
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    listen_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd_ < 0) return false;

    int opt = 1;
    setsockopt(listen_fd_, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port_));
    if (inet_pton(AF_INET, bind_addr_.c_str(), &addr.sin_addr) != 1) {
        std::cerr << "Invalid bind address: " << bind_addr_ << "\n";
        return false;
    }

    if (bind(listen_fd_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "Failed to bind " << bind_addr_ << ":" << port_ << "\n";
        return false;
    }
    if (listen(listen_fd_, 64) < 0) return false;

    running_ = true;
    accept_thread_ = std::thread(&HttpServer::accept_loop, this);
    std::cout << "HTTP server listening on " << bind_addr_ << ":" << port_ << "\n";
    return true;
}

void HttpServer::stop() {
    running_ = false;
    if (listen_fd_ >= 0) {
#ifdef _WIN32
        closesocket(listen_fd_);
#else
        close(listen_fd_);
#endif
        listen_fd_ = -1;
    }
    if (accept_thread_.joinable()) accept_thread_.join();
#ifdef _WIN32
    WSACleanup();
#endif
}

void HttpServer::accept_loop() {
    while (running_.load()) {
        sockaddr_in client_addr{};
        socklen_t len = sizeof(client_addr);
        int fd = accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_addr), &len);
        if (fd < 0) continue;
        std::thread(&HttpServer::handle_client, this, fd).detach();
    }
}

static std::string url_decode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            try {
                int hex = std::stoi(s.substr(i + 1, 2), nullptr, 16);
                if (hex < 0 || hex > 255) return out;
                out.push_back(static_cast<char>(hex));
                i += 2;
            } catch (...) {
                // Malformed percent-encoding: leave the '%' literal.
                out.push_back(s[i]);
            }
        } else if (s[i] == '+') {
            out.push_back(' ');
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

void HttpServer::handle_client(int client_fd) {
    char buffer[8192];
#ifdef _WIN32
    int n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
#else
    ssize_t n = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
#endif
    if (n <= 0) {
#ifdef _WIN32
        closesocket(client_fd);
#else
        close(client_fd);
#endif
        return;
    }
    buffer[n] = '\0';
    std::string request(buffer);

    std::string method, path, body;
    size_t first_line_end = request.find("\r\n");
    if (first_line_end != std::string::npos) {
        std::string line = request.substr(0, first_line_end);
        std::istringstream iss(line);
        iss >> method >> path;
    }
    size_t body_start = request.find("\r\n\r\n");
    if (body_start != std::string::npos) {
        body = request.substr(body_start + 4);
    }

    path = url_decode(path);
    auto [status, response_body] = handler_(method, path, body);

    std::ostringstream response;
    response << "HTTP/1.1 " << status << " OK\r\n"
             << "Content-Type: application/json\r\n"
             << "Access-Control-Allow-Origin: *\r\n"
             << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
             << "Access-Control-Allow-Headers: Content-Type\r\n"
             << "Content-Length: " << response_body.size() << "\r\n"
             << "Connection: close\r\n\r\n"
             << response_body;

    std::string resp = response.str();
#ifdef _WIN32
    send(client_fd, resp.c_str(), static_cast<int>(resp.size()), 0);
    closesocket(client_fd);
#else
    send(client_fd, resp.c_str(), resp.size(), 0);
    close(client_fd);
#endif
}

}  // namespace thermokernel
