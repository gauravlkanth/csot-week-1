#include "engine.hpp"

#include <dlfcn.h>
#include <x86intrin.h>

#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "strategy.hpp"

Engine::Engine(std::string& strategy_path) {
    strategy_handle = dlopen(strategy_path.c_str(), RTLD_NOW);
    auto make_strategy = (csot::Strategy * (*)())(dlsym(strategy_handle, "create_strategy"));
    if (!make_strategy) {
        std::cerr << "Failed to find symbol create_strategy\n";
        return;
    }

    strategy = make_strategy();
    std::cout << "Strategy loaded successfully\n";
}

void Engine::load_data(std::string& data) {
    std::ifstream file(data);
    if (!file.is_open()) {
        std::cerr << "Failed to open " << data << "\n";
        return;
    }

    // populate ticks and symbols
    std::string line;
    std::getline(file, line);
    while (std::getline(file, line)) {
        std::stringstream ss(line);
        std::string token;
        csot::Tick tick;

        std::getline(ss, token, ',');
        tick.timestamp_ns = std::stoull(token);

        std::getline(ss, token, ',');
        auto [iter, symbol] = symbol_pool.insert(token);
        tick.symbol = std::string_view(*iter);

        std::getline(ss, token, ',');
        tick.bid_px = std::stod(token);
        std::getline(ss, token, ',');
        tick.ask_px = std::stod(token);
        std::getline(ss, token, ',');
        tick.bid_qty = std::stoul(token);
        std::getline(ss, token, ',');
        tick.ask_qty = std::stoul(token);

        ticks.push_back(tick);
    }
}

void Engine::run() {
    strategy->on_init();

    for (const csot::Tick& t : ticks) {
        strategy->on_tick(t);
        uint64_t start = __rdtsc();
        std::vector<csot::Order> orders = strategy->on_tick(t);
        uint64_t end = __rdtsc();
        latency_histogram.record(end - start);
        for (const csot::Order& o : orders) {
            strategy->on_fill(o, o.price, o.qty);
        }
    }
}
