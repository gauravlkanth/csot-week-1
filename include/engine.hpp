#include <iostream>
#include <string>
#include <unordered_set>

#include "histogram.hpp"
#include "strategy.hpp"

class Engine {
   public:
    Engine(std::string& strategy_path);
    void run();
    void load_data(std::string& data);
    void print_latency_stats() const {
        latency_histogram.print(std::cout);
    }

   private:
    std::vector<csot::Tick> ticks;
    std::unordered_set<std::string> symbol_pool;

    void* strategy_handle = nullptr;
    csot::Strategy* strategy = nullptr;

    csot::LatencyHistogram latency_histogram;
};
