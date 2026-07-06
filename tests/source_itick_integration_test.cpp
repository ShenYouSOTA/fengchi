#include "fengchi/source/itick_websocket_source.hpp"

#include <ixwebsocket/IXWebSocketServer.h>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace fengchi {
namespace {

class ITickWebSocketIntegrationTest : public ::testing::Test {
protected:
    static constexpr int kPort = 19000;

    void SetUp() override {
        server_ = std::make_unique<ix::WebSocketServer>(kPort, "127.0.0.1");

        server_->setOnConnectionCallback(
            [this](std::weak_ptr<ix::WebSocket> ws, std::shared_ptr<ix::ConnectionState>) {
                if (auto client = ws.lock()) {
                    client->setOnMessageCallback(
                        [this, client](const ix::WebSocketMessagePtr& msg) {
                            if (!msg) return;

                            if (msg->type == ix::WebSocketMessageType::Open) {
                                client->send(
                                    R"({"code":1,"resAc":"auth","msg":"authenticated"})");
                                return;
                            }

                            if (msg->type != ix::WebSocketMessageType::Message) return;

                            {
                                std::lock_guard<std::mutex> lock(records_mutex_);
                                received_messages_.push_back(msg->str);
                            }

                            if (msg->str.find("\"ac\":\"ping\"") != std::string::npos) {
                                client->send(
                                    R"({"resAc":"pong","data":{"params":"0"}})");
                            } else if (msg->str.find("\"ac\":\"subscribe\"") !=
                                       std::string::npos) {
                                client->send(R"({"code":1,"resAc":"subscribe","msg":"subscribe "
                                                "Successfully"})");
                                // Push a synthetic tick after a short delay to exercise the handler.
                                std::thread([client] {
                                    std::this_thread::sleep_for(std::chrono::milliseconds{50});
                                    client->send(R"({"code":1,"data":{"s":"MOCK","r":"US","ld":1.0,"type":"tick"}})");
                                }).detach();
                            }
                        });
                }
            });

        ASSERT_TRUE(server_->listenAndStart());
        // Give the server thread a moment to start accepting connections.
        std::this_thread::sleep_for(std::chrono::milliseconds{100});
    }

    void TearDown() override {
        if (server_) server_->stop();
    }

    std::unique_ptr<ix::WebSocketServer> server_;
    std::mutex records_mutex_;
    std::vector<std::string> received_messages_;
};

TEST_F(ITickWebSocketIntegrationTest, ConnectAuthSubscribeAndReceive) {
    SourceConfig cfg;
    cfg.endpoint = "ws://127.0.0.1:19000";
    cfg.token = "test-token";
    cfg.symbols = {"MOCK$US"};
    cfg.types = {SubscriptionType::Tick};
    cfg.heartbeat_interval = std::chrono::seconds{1};
    cfg.connect_timeout = std::chrono::seconds{5};

    ITickWebSocketSource source(cfg);

    std::atomic<std::size_t> tick_count{0};
    source.set_message_handler([&tick_count](const RawMessageView& msg) {
        const std::string_view sv = msg.as_string_view();
        if (sv.find("\"type\":\"tick\"") != std::string_view::npos) {
            ++tick_count;
        }
    });

    ASSERT_TRUE(source.start());
    ASSERT_TRUE(source.running());
    ASSERT_TRUE(source.subscribe(cfg.symbols, cfg.types));

    // Wait for the synthetic tick and at least one heartbeat.
    std::this_thread::sleep_for(std::chrono::seconds{2});

    source.stop();

    EXPECT_GE(tick_count.load(), 1u);

    {
        std::lock_guard<std::mutex> lock(records_mutex_);
        bool saw_ping = false;
        bool saw_subscribe = false;
        for (const auto& m : received_messages_) {
            if (m.find("\"ac\":\"ping\"") != std::string::npos) saw_ping = true;
            if (m.find("\"ac\":\"subscribe\"") != std::string::npos) saw_subscribe = true;
        }
        EXPECT_TRUE(saw_subscribe) << "server did not receive subscribe message";
        EXPECT_TRUE(saw_ping) << "server did not receive heartbeat ping";
    }
}

} // namespace
} // namespace fengchi
