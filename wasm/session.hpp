#pragma once

#include "simulation.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace delivery {

// One in-memory session for the web page. Every call returns a JSON string.
// "ok" is true when the call worked. A failed call leaves the previous city
// in place and returns ok false with error set to one sentence.
class WebSession {
public:
    // O(V + E + orders). Depot is node 0. Capacity is the first truck.
    std::string load_demo(const std::string& map_text, const std::string& orders_text, int capacity);

    // O(N + E + orders). Same limits as the generator: 50 to 10000 nodes.
    std::string generate(std::uint32_t seed, int nodes, int orders, int capacity);

    std::string add_truck(int capacity);
    std::string add_order(const std::string& sender, const std::string& recipient, int weight,
                          int priority, int destination);
    std::string load_orders(const std::string& text);
    std::string dispatch();
    std::string step();

    // 0 is nearest neighbour. 1 is 2-opt. The choice is used by the next dispatch.
    std::string set_method(int method);

    // Closes or reopens one undirected road and reroutes trucks already out.
    std::string set_road(int from, int to, bool open);

    // Rebuilds the last successful demo load or generated city.
    std::string reset();

    // O(N + E + orders + log). Empty city when nothing is loaded.
    std::string snapshot() const;

private:
    struct Recipe {
        bool generated = false;
        std::string map_text;
        std::string orders_text;
        int capacity = 0;
        std::uint32_t seed = 0;
        int nodes = 0;
        int orders = 0;
    };

    std::string fail(const std::string& message) const;

    std::unique_ptr<Simulation> sim_;
    Recipe recipe_;
};

}  // namespace delivery
