#include "protocol/mgmt_protocol.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include "common/time_utils.hpp"

namespace thesis::proto {

namespace {

constexpr uint32_t MAX_FRAME_BYTES = 32U * 1024U * 1024U;

bool writeAll(int fd, const void* buf, std::size_t len) {
    const auto* ptr = static_cast<const uint8_t*>(buf);
    std::size_t remaining = len;
    while (remaining > 0) {
        ssize_t n = ::send(fd, ptr, remaining, MSG_NOSIGNAL);
        if (n <= 0) return false;
        ptr += n;
        remaining -= static_cast<std::size_t>(n);
    }
    return true;
}

bool readAll(int fd, void* buf, std::size_t len) {
    auto* ptr = static_cast<uint8_t*>(buf);
    std::size_t remaining = len;
    while (remaining > 0) {
        ssize_t n = ::recv(fd, ptr, remaining, 0);
        if (n <= 0) return false;
        ptr += n;
        remaining -= static_cast<std::size_t>(n);
    }
    return true;
}

}  // namespace

nlohmann::json makeEnvelope(const std::string& type,
                            const std::string& node_name,
                            const nlohmann::json& payload,
                            const std::string& req_id) {
    return {
        {"type", type},
        {"node_name", node_name},
        {"req_id", req_id.empty() ? generateUniqueId("req") : req_id},
        {"timestamp_ms", nowEpochMs()},
        {"payload", payload}
    };
}

bool sendFrame(int sock_fd, const nlohmann::json& msg, std::mutex& write_mtx) {
    if (sock_fd < 0) return false;
    std::string body = msg.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    if (body.size() > MAX_FRAME_BYTES) return false;
    uint32_t net_len = htonl(static_cast<uint32_t>(body.size()));
    std::lock_guard<std::mutex> lk(write_mtx);
    if (!writeAll(sock_fd, &net_len, sizeof(net_len))) return false;
    return writeAll(sock_fd, body.data(), body.size());
}

bool recvFrame(int sock_fd, nlohmann::json& out_msg) {
    if (sock_fd < 0) return false;
    uint32_t net_len = 0;
    if (!readAll(sock_fd, &net_len, sizeof(net_len))) return false;
    uint32_t len = ntohl(net_len);
    if (len == 0 || len > MAX_FRAME_BYTES) return false;
    std::string buf(len, '\0');
    if (!readAll(sock_fd, buf.data(), len)) return false;
    try {
        out_msg = nlohmann::json::parse(buf);
        return true;
    } catch (...) {
        return false;
    }
}

}  // namespace thesis::proto
