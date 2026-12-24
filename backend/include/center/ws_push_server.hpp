#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <nlohmann/json.hpp>

#define ASIO_STANDALONE
#include <websocketpp/config/asio_no_tls.hpp>
#include <websocketpp/server.hpp>

namespace thesis {

class WsPushServer {
public:
    WsPushServer() = default;
    ~WsPushServer();

    WsPushServer(const WsPushServer&) = delete;
    WsPushServer& operator=(const WsPushServer&) = delete;

    bool start(uint16_t port);
    void stop();

    void broadcastEvent(const std::string& event_type, const nlohmann::json& data);
    void broadcastRawJson(const nlohmann::json& raw_msg);
    std::size_t clientCount() const;

private:
    using WsServer = websocketpp::server<websocketpp::config::asio>;
    using ConSet = std::set<websocketpp::connection_hdl,
                            std::owner_less<websocketpp::connection_hdl>>;

    WsServer server_;
    ConSet connections_;
    mutable std::mutex conn_mtx_;
    std::unique_ptr<std::thread> worker_;
    std::atomic<bool> running_{false};
};

}  // namespace thesis
