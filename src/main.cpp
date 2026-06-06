#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "engine.hpp"
#include "strategy.hpp"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <strategy.so> <data.csv>\n";
        return 1;
    }

    std::string strategy_path = argv[1];
    std::string data_path = argv[2];

    Engine engine(strategy_path);
    engine.load_data(data_path);
    engine.run();
    engine.print_latency_stats();

    return 0;
}