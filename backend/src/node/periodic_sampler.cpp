#include "node/periodic_sampler.hpp"
#include <algorithm>
#include <chrono>
#include "common/logger.hpp"
#include "common/time_utils.hpp"
#include "protocol/mgmt_protocol.hpp"

namespace thesis {

PeriodicSampler::PeriodicSampler(const std::string& node_name, ResourceTree& tree, NodeTcpClient& tcp_client)
    : node_name_(node_name), tree_(tree), tcp_client_(tcp_client) {}

PeriodicSampler::~PeriodicSampler() {
    stop();
}

void PeriodicSampler::start() {
    if (running_.exchange(true)) return;
    worker_ = std::thread(&PeriodicSampler::sampleLoop, this);
}

void PeriodicSampler::stop() {
    if (!running_.exchange(false)) return;
    cv_.notify_all();
    if (worker_.joinable()) worker_.join();
}

void PeriodicSampler::configure(const nlohmann::json& cfg) {
    std::lock_guard<std::mutex> lk(mtx_);
    bool enable = cfg.value("enable", true);
    if (!enable) {
        flushBufferLocked();
        active_ = false;
        run_id_.clear();
        stage_.clear();
        paths_.clear();
        return;
    }
    flushBufferLocked();
    run_id_ = cfg.value("run_id", "");
    stage_ = cfg.value("stage", "测试执行");
    interval_ms_ = std::clamp(cfg.value("interval_ms", 500), 50, 60000);
    batch_size_ = static_cast<std::size_t>(std::clamp(cfg.value("batch_size", 8), 1, 100));
    paths_.clear();
    if (cfg.contains("paths") && cfg["paths"].is_array()) {
        for (const auto& item : cfg["paths"]) {
            if (item.is_string() && !item.get<std::string>().empty()) {
                paths_.push_back(tree_.resolveLocalPath(item.get<std::string>()));
            }
        }
    }
    active_ = !paths_.empty();
    cv_.notify_all();
    LOG_INFO("PeriodicSampler:" + node_name_,
             "周期采样已配置: run=" + run_id_ + ", 指标数=" + std::to_string(paths_.size()) +
             ", 周期=" + std::to_string(interval_ms_) + "ms");
}

void PeriodicSampler::stopSampling() {
    std::lock_guard<std::mutex> lk(mtx_);
    flushBufferLocked();
    active_ = false;
    run_id_.clear();
    stage_.clear();
    paths_.clear();
}

void PeriodicSampler::flushBufferLocked() {
    if (buffer_.empty()) return;
    nlohmann::json payload = {
        {"run_id", run_id_},
        {"stage", stage_},
        {"node_name", node_name_},
        {"samples", buffer_}
    };
    buffer_.clear();
    tcp_client_.sendUplink(proto::MSG_SAMPLE_BATCH, payload);
}

void PeriodicSampler::sampleLoop() {
    int64_t last_flush_steady = nowSteadyMs();
    while (running_.load()) {
        int sleep_ms = 300;
        std::vector<std::string> current_paths;
        std::string cur_run;
        std::string cur_stage;
        bool is_active = false;
        {
            std::unique_lock<std::mutex> lk(mtx_);
            if (!active_) {
                cv_.wait_for(lk, std::chrono::milliseconds(300), [this]() { return !running_.load() || active_; });
            }
            if (!running_.load()) break;
            is_active = active_;
            sleep_ms = interval_ms_;
            current_paths = paths_;
            cur_run = run_id_;
            cur_stage = stage_;
        }

        if (!is_active || current_paths.empty()) continue;

        const auto next_tick_steady =
            std::chrono::steady_clock::now() + std::chrono::milliseconds(sleep_ms);

        if (pre_sample_refresh_) {
            try {
                pre_sample_refresh_();
            } catch (...) {
            }
        }
        tree_.refreshDynamicAttributes();

        const int64_t ts_epoch = nowEpochMs();
        const int64_t ts_steady = nowSteadyMs();
        std::vector<nlohmann::json> collected;
        for (const auto& p : current_paths) {
            auto val = tree_.readValueByQuery(p);
            if (val.has_value()) {
                double numeric_val = 0.0;
                bool has_numeric = false;
                if (val->is_number()) {
                    numeric_val = val->get<double>();
                    has_numeric = true;
                } else if (val->is_boolean()) {
                    numeric_val = val->get<bool>() ? 1.0 : 0.0;
                    has_numeric = true;
                } else if (val->is_string()) {
                    try {
                        std::size_t idx = 0;
                        const std::string s = val->get<std::string>();
                        double parsed = std::stod(s, &idx);
                        if (idx == s.size()) {
                            numeric_val = parsed;
                            has_numeric = true;
                        }
                    } catch (...) {
                    }
                }
                collected.push_back({
                    {"run_id", cur_run},
                    {"stage", cur_stage},
                    {"node_name", node_name_},
                    {"metric_path", p},
                    {"timestamp_ms", ts_epoch},
                    {"steady_ms", ts_steady},
                    {"value_text", val->is_string() ? val->get<std::string>() : val->dump()},
                    {"numeric_value", has_numeric ? nlohmann::json(numeric_val) : nlohmann::json(nullptr)}
                });
            }
        }

        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (active_ && cur_run == run_id_) {
                for (auto& s : collected) {
                    buffer_.push_back(std::move(s));
                }
                if (buffer_.size() >= batch_size_ || (ts_steady - last_flush_steady) >= 1000) {
                    flushBufferLocked();
                    last_flush_steady = ts_steady;
                }
            }
        }

        const auto now_tp = std::chrono::steady_clock::now();
        if (now_tp < next_tick_steady) {
            std::this_thread::sleep_until(next_tick_steady);
        }
    }
}

}  // namespace thesis
