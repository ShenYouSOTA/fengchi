#include "fengchi/source/itick_websocket_source.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <thread>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <itick-token> [symbol]\n", argv[0]);
        std::fprintf(stderr, "  example: %s 2abf... AAPL$US\n", argv[0]);
        return 1;
    }

    const char* token = argv[1];
    const char* symbol = (argc >= 3) ? argv[2] : "AAPL$US";

    fengchi::SourceConfig cfg;
    cfg.token = token;
    cfg.symbols = {symbol};
    cfg.types = {fengchi::SubscriptionType::Quote};

    fengchi::ITickWebSocketSource source(cfg);

    std::atomic<std::uint64_t> message_count{0};
    source.set_message_handler([&message_count](const fengchi::RawMessageView& msg) {
        ++message_count;
        std::printf("[%llu] %.*s\n",
                    static_cast<unsigned long long>(message_count.load()),
                    static_cast<int>(msg.size),
                    reinterpret_cast<const char*>(msg.data));
    });

    std::fprintf(stderr, "[fengchi] connecting to %s for %s\n", cfg.endpoint.c_str(), symbol);
    if (!source.start()) {
        std::fprintf(stderr, "[fengchi] failed to connect or authenticate\n");
        return 1;
    }

    if (!source.subscribe(cfg.symbols, cfg.types)) {
        std::fprintf(stderr, "[fengchi] failed to subscribe\n");
        return 1;
    }

    std::fprintf(stderr, "[fengchi] running for 90 seconds...\n");
    std::this_thread::sleep_for(std::chrono::seconds{90});

    source.stop();
    std::fprintf(stderr, "[fengchi] received %llu messages\n",
                 static_cast<unsigned long long>(message_count.load()));
    return 0;
}
