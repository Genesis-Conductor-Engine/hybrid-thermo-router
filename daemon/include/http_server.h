#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include <vector>

namespace thermokernel {

using RequestHandler = std::function<std::pair<int, std::string>(const std::string& method,
                                                                  const std::string& path,
                                                                  const std::string& body)>;

class HttpServer {
   public:
    HttpServer(const std::string& bind_addr, int port, RequestHandler handler);
    ~HttpServer();

    bool start();
    void stop();
    bool running() const { return running_.load(); }

   private:
    void accept_loop();
    void handle_client(int client_fd);

    std::string bind_addr_;
    int port_;
    int listen_fd_{-1};
    std::atomic<bool> running_{false};
    std::thread accept_thread_;
    RequestHandler handler_;
};

}  // namespace thermokernel
