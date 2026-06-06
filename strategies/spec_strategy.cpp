#include <pmmintrin.h>
#include <xmmintrin.h>

#include <array>
#include <cmath>
#include <stdexcept>

#include "strategy.hpp"

// Separate your constants!
#define MAX_SYMBOLS 4
#define WINDOW 64
// Precompute the bitmask for the circular buffer (Only works if WINDOW is a power of 2)
#define WINDOW_MASK (WINDOW - 1)
// Let the compiler fold the division into a constant multiplier
constexpr double WINDOW_INV = 1.0 / WINDOW;

class SpecStrategy : public csot::Strategy {
   public:
    void on_init() override {
        _mm_setcsr(_mm_getcsr() | 0x8040);
    }

    std::vector<csot::Order> on_tick(const csot::Tick& t) override {
        const double current_mid = (t.bid_px + t.ask_px) * 0.5;
        const size_t idx = get_symbol_index(t.symbol);

        double& sum = data.sum[idx];
        double& sq_sum = data.sq_sum[idx];
        uint32_t& count = data.count[idx];
        uint32_t& head = data.head[idx];
        int32_t& position = data.position[idx];
        double* mid = data.mid[idx];

        if (count < WINDOW) [[unlikely]] {
            mid[head] = current_mid;
            sum += current_mid;

            head = (head + 1) & WINDOW_MASK;
            count++;
            sq_sum += current_mid * current_mid;

            if (count < WINDOW) {
                return {};
            }
        } else [[likely]] {
            const double oldest_mid = mid[head];
            mid[head] = current_mid;

            head = (head + 1) & WINDOW_MASK;

            const double delta = current_mid - oldest_mid;
            const double sigma = current_mid + oldest_mid;
            sum += delta;
            sq_sum += sigma * delta;
        }

        const double mean = sum * WINDOW_INV;
        double variance = std::fma(-mean, mean, sq_sum * WINDOW_INV);

        if (variance < 1e-18) [[unlikely]] {
            return {};
        }
        const double diff = current_mid - mean;
        const double diff_sq = diff * diff;

        uint32_t size = 0;
        csot::Order::Side side;
        double price;

        if (position == 0) [[likely]] {
            if (diff_sq >= 4.0 * variance) [[unlikely]] {
                side = (diff > 0.0) ? csot::Order::Side::SELL : csot::Order::Side::BUY;
                price = (diff > 0.0) ? t.bid_px : t.ask_px;
                size = 1;
            }
        } else [[unlikely]] {
            if (diff_sq <= 0.25 * variance) [[unlikely]] {
                side = (position > 0) ? csot::Order::Side::SELL : csot::Order::Side::BUY;
                price = (position > 0) ? t.bid_px : t.ask_px;
                size = static_cast<uint32_t>(std::abs(position));
            }
        }

        if (size == 0) [[likely]] {
            return {};
        }

        std::vector<csot::Order> out;
        out.emplace_back(side, t.symbol, price, size);
        return out;
        // const bool is_flat = (position == 0);
        // const bool cross_entry = (diff_sq >= 4.0 * variance);
        // const bool cross_exit = (diff_sq <= 0.25 * variance);

        // const bool do_entry = is_flat & cross_entry;
        // const bool do_exit = (!is_flat) & cross_exit;

        // if (do_entry | do_exit) [[unlikely]] {
        //     const uint32_t size = do_entry ? 1 : static_cast<uint32_t>(std::abs(position));
        //     const bool is_buy = do_entry ? (diff < 0.0) : (position < 0);

        //     const auto side = is_buy ? csot::Order::Side::BUY : csot::Order::Side::SELL;
        //     const double price = is_buy ? t.ask_px : t.bid_px;

        //     // RVO-friendly Forwarding for zero-copy heap allocation
        //     std::vector<csot::Order> out;
        //     out.emplace_back(side, t.symbol, price, size);
        //     return out;
        // }

        // return {};
    }

    void on_fill(const csot::Order& o, double fill_price, uint32_t fill_qty) override {
        int32_t& position = data.position[get_symbol_index(o.symbol)];
        if (o.side == csot::Order::Side::BUY) {
            position += fill_qty;
        } else {
            position -= fill_qty;
        }
    };

   private:
    struct StrategyData {
        double sum[MAX_SYMBOLS]{};
        double sq_sum[MAX_SYMBOLS]{};
        uint32_t count[MAX_SYMBOLS]{};
        uint32_t head[MAX_SYMBOLS]{};
        int32_t position[MAX_SYMBOLS]{};

        alignas(64) double mid[MAX_SYMBOLS][WINDOW]{};
    };

    StrategyData data;

    // The pointer array MUST be MAX_SYMBOLS
    alignas(64) std::array<const char*, MAX_SYMBOLS> symbol_pointers{};
    size_t num_symbols = 0;

    __attribute__((always_inline)) size_t get_symbol_index(std::string_view symbol) {
        const char* incoming_ptr = symbol.data();
        for (size_t i = 0; i < num_symbols; i++) {
            if (symbol_pointers[i] == incoming_ptr) [[likely]] {
                return i;
            }
        }

        size_t new_id = num_symbols++;
        symbol_pointers[new_id] = incoming_ptr;

        return new_id;
    }
};

extern "C" csot::Strategy* create_strategy() {
    return new SpecStrategy();
}