#include "fengchi/source/itick_websocket_source.hpp"
#include "testing/wait_utils.hpp"

#include <ixwebsocket/IXWebSocketServer.h>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>

namespace fengchi {
namespace {

class WebSocketFailureTest : public ::testing::Test {
  protected:
    static constexpr int kPort = 19001;

    struct ServerGuard {
        std::unique_ptr<ix::WebSocketServer> server;

        ServerGuard()                         = default;
        ServerGuard(ServerGuard&&)            = default;
        ServerGuard& operator=(ServerGuard&&) = default;

        ~ServerGuard() {
            if (server) server->stop();
        }
    };

    ServerGuard make_server(std::function<void(std::shared_ptr<ix::WebSocket>)> on_open) {
        ServerGuard guard;
        guard.server = std::make_unique<ix::WebSocketServer>(kPort, "127.0.0.1");
        guard.server->setOnConnectionCallback(
            [on_open](std::weak_ptr<ix::WebSocket> ws, std::shared_ptr<ix::ConnectionState>) {
                if (auto client = ws.lock()) {
                    client->setOnMessageCallback([on_open, client](const ix::WebSocketMessagePtr& msg) {
                        if (msg && msg->type == ix::WebSocketMessageType::Open) {
                            on_open(client);
                        }
                    });
                }
            });
        EXPECT_TRUE(guard.server->listenAndStart());
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        return guard;
    }
};

TEST_F(WebSocketFailureTest, EmptyTokenRejected) {
    SourceConfig cfg;
    cfg.endpoint = "ws://127.0.0.1:19001";
    cfg.token    = "";

    ITickWebSocketSource source(cfg);
    EXPECT_FALSE(source.start());
}

TEST_F(WebSocketFailureTest, AuthFailureRejected) {
    auto server = make_server([](std::shared_ptr<ix::WebSocket> client) {
        client->send(R"({"code":0,"resAc":"auth","msg":"invalid token"})");
    });

    SourceConfig cfg;
    cfg.endpoint        = "ws://127.0.0.1:19001";
    cfg.token           = "bad-token";
    cfg.connect_timeout = std::chrono::seconds{5};

    ITickWebSocketSource source(cfg);
    EXPECT_FALSE(source.start());
}

TEST_F(WebSocketFailureTest, ConnectTimeoutRejected) {
    auto server = make_server([](std::shared_ptr<ix::WebSocket> /*client*/) {
        // Intentionally do not send the auth response.
    });

    SourceConfig cfg;
    cfg.endpoint        = "ws://127.0.0.1:19001";
    cfg.token           = "test-token";
    cfg.connect_timeout = std::chrono::seconds{1};

    ITickWebSocketSource source(cfg);
    EXPECT_FALSE(source.start());
}

} // namespace
} // namespace fengchi
