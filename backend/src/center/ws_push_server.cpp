#include "center/ws_push_server.hpp"
#include "common/logger.hpp"
#include "common/time_utils.hpp"

namespace thesis {

WsPushServer::~WsPushServer() {
    stop();
}

bool WsPushServer::start(uint16_t port) {
    if (running_.load()) return true;
    try {
        server_.clear_access_channels(websocketpp::log::alevel::all);
        server_.clear_error_channels(websocketpp::log::elevel::all);
        server_.init_asio();
        server_.set_reuse_addr(true);

        server_.set_open_handler([this](websocketpp::connection_hdl hdl) {
            std::lock_guard<std::mutex> lk(conn_mtx_);
            connections_.insert(hdl);
        });
        server_.set_close_handler([this](websocketpp::connection_hdl hdl) {
            std::lock_guard<std::mutex> lk(conn_mtx_);
            connections_.erase(hdl);
        });

        server_.listen(port);
        server_.start_accept();
        running_.store(true);
        worker_ = std::make_unique<std::thread>([this, port]() {
            LOG_INFO("WsPushServer", "WebSocket 状态推送服务已启动, 端口: " + std::to_string(port));
            try {
                server_.run();
            } catch (const std::exception& ex) {
                LOG_ERROR("WsPushServer", std::string("WebSocket 运行异常: ") + ex.what());
            }
        });
        return true;
    } catch (const std::exception& ex) {
        LOG_ERROR("WsPushServer", std::string("启动失败: ") + ex.what());
        return false;
    }
}

void WsPushServer::stop() {
    if (!running_.exchange(false)) return;
    try {
        server_.stop_listening();
        {
            std::lock_guard<std::mutex> lk(conn_mtx_);
            for (const auto& hdl : connections_) {
                websocketpp::lib::error_code ec;
                server_.close(hdl, websocketpp::close::status::going_away, "shutdown", ec);
            }
            connections_.clear();
        }
        server_.stop();
    } catch (...) {
    }
    if (worker_ && worker_->joinable()) {
        worker_->join();
    }
}

void WsPushServer::broadcastEvent(const std::string& event_type, const nlohmann::json& data) {
    if (!running_.load()) return;
    nlohmann::json msg = {
        {"event", event_type},
        {"timestamp_ms", nowEpochMs()},
        {"data", data}
    };
    broadcastRawJson(msg);
}

void WsPushServer::broadcastRawJson(const nlohmann::json& raw_msg) {
    if (!running_.load()) return;
    const std::string serialized = raw_msg.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    std::lock_guard<std::mutex> lk(conn_mtx_);
    for (const auto& hdl : connections_) {
        try {
            websocketpp::lib::error_code ec;
            server_.send(hdl, serialized, websocketpp::frame::opcode::text, ec);
        } catch (...) {
        }
    }
}

std::size_t WsPushServer::clientCount() const {
    std::lock_guard<std::mutex> lk(conn_mtx_);
    return connections_.size();
}

}  // namespace thesis
