#include "fengchi/source/itick_websocket_source.hpp"

#include <ixwebsocket/IXWebSocket.h>

#include <chrono>
#include <cstdio>
#include <sstream>
#include <string>
#include <thread>

namespace fengchi {

namespace {

[[nodiscard]] std::uint64_t now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

[[nodiscard]] std::string json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += c;      break;
        }
    }
    return out;
}

} // namespace

ITickWebSocketSource::ITickWebSocketSource(SourceConfig cfg)
    : cfg_(std::move(cfg)), ws_(std::make_unique<ix::WebSocket>()) {}

ITickWebSocketSource::~ITickWebSocketSource() { stop(); }

void ITickWebSocketSource::set_message_handler(SourceMessageHandler handler) {
    std::lock_guard<std::mutex> lock(handler_mutex_);
    handler_ = std::move(handler);
}

bool ITickWebSocketSource::start() {
    if (running_.exchange(true)) {
        return true; // already running
    }

    if (cfg_.token.empty()) {
        std::fprintf(stderr, "[itick] token is empty\n");
        running_ = false;
        return false;
    }

    // Reset promise so that a previous failed attempt does not poison futures.
    auth_promise_ = std::promise<bool>{};
    std::future<bool> auth_future = auth_promise_.get_future();

    ws_->setUrl(cfg_.endpoint);
    ws_->setExtraHeaders({{"token", cfg_.token}});
    ws_->setPingInterval(0); // we drive heartbeat ourselves

    ws_->setOnMessageCallback([this](const ix::WebSocketMessagePtr& msg) {
        if (!msg) return;

        switch (msg->type) {
            case ix::WebSocketMessageType::Open:
                std::fprintf(stderr, "[itick] connected to %s\n", cfg_.endpoint.c_str());
                break;
            case ix::WebSocketMessageType::Close:
                running_ = false;
                authenticated_ = false;
                heartbeat_cv_.notify_one();
                break;
            case ix::WebSocketMessageType::Error:
                std::fprintf(stderr, "[itick] error: %s\n", msg->errorInfo.reason.c_str());
                resolve_auth(false);
                break;
            case ix::WebSocketMessageType::Message:
                on_message(msg->str);
                break;
            default:
                break;
        }
    });

    ws_->start();

    // Wait briefly for the server to accept or reject authentication.
    if (auth_future.wait_for(cfg_.connect_timeout) == std::future_status::timeout) {
        std::fprintf(stderr, "[itick] auth handshake timed out\n");
        stop();
        return false;
    }

    if (!auth_future.get()) {
        stop();
        return false;
    }

    heartbeat_thread_ = std::thread([this] { run_heartbeat(); });
    return true;
}

void ITickWebSocketSource::stop() {
    std::call_once(stop_once_, [this] {
        running_ = false;
        authenticated_ = false;
        heartbeat_cv_.notify_one();
        if (ws_) {
            ws_->stop();
        }
        if (heartbeat_thread_.joinable()) {
            heartbeat_thread_.join();
        }
    });
}

bool ITickWebSocketSource::subscribe(const std::vector<std::string>& symbols,
                                      const std::vector<SubscriptionType>& types) {
    if (!running_ || !authenticated_ || symbols.empty() || types.empty()) {
        return false;
    }
    const std::string msg = build_subscribe_message(symbols, types);
    return ws_->send(msg).success;
}

bool ITickWebSocketSource::running() const noexcept { return running_ && authenticated_; }

void ITickWebSocketSource::run_heartbeat() {
    while (running_) {
        std::unique_lock<std::mutex> lock(heartbeat_mutex_);
        heartbeat_cv_.wait_for(lock, cfg_.heartbeat_interval, [this] { return !running_.load(); });
        if (!running_) break;

        const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();

        std::ostringstream oss;
        oss << "{\"ac\":\"ping\",\"params\":\"" << now_ms << "\"}";
        ws_->send(oss.str());
    }
}

void ITickWebSocketSource::on_message(std::string_view payload) {
    // Auth response: { "code": 1, "resAc": "auth", "msg": "authenticated" }
    if (payload.find("\"resAc\":\"auth\"") != std::string_view::npos) {
        if (payload.find("\"code\":1") != std::string_view::npos) {
            authenticated_ = true;
            resolve_auth(true);
            std::fprintf(stderr, "[itick] authenticated\n");
        } else {
            resolve_auth(false);
            std::fprintf(stderr, "[itick] authentication failed\n");
        }
        return;
    }

    SourceMessageHandler local_handler;
    {
        std::lock_guard<std::mutex> lock(handler_mutex_);
        local_handler = handler_;
    }

    if (local_handler) {
        RawMessageView view;
        view.data = reinterpret_cast<const std::byte*>(payload.data());
        view.size = payload.size();
        view.received_ns = now_ns();
        local_handler(view);
    }
}

void ITickWebSocketSource::resolve_auth(bool success) {
    try {
        auth_promise_.set_value(success);
    } catch (...) {
        // promise already satisfied on reconnect or duplicate events; ignore
    }
}

std::string ITickWebSocketSource::build_subscribe_message(
    const std::vector<std::string>& symbols,
    const std::vector<SubscriptionType>& types) const {

    std::ostringstream oss;
    oss << "{\"ac\":\"subscribe\",\"params\":\"";

    for (std::size_t i = 0; i < symbols.size(); ++i) {
        if (i > 0) oss << ',';
        oss << json_escape(symbols[i]);
    }
    oss << "\",\"types\":\"";

    for (std::size_t i = 0; i < types.size(); ++i) {
        if (i > 0) oss << ',';
        oss << to_string(types[i]);
    }
    oss << "\"}";
    return oss.str();
}

} // namespace fengchi
