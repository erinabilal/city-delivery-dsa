#pragma once

#include <cstdint>
#include <string>

namespace delivery {

// A city file and an order file produced from one seed.
// The same seed, node count, and order count always rebuild these strings.
struct GeneratedCity {
    std::string map_text;
    std::string orders_text;
    int nodes = 0;
    int roads = 0;
    int orders = 0;
};

// O(N + E * D) where D is the degree while duplicate roads are rejected.
// Nodes must be 50 to 10000. Orders must be 0 to 100000.
// Node 0 is the depot. A spanning tree keeps the city connected, then extra
// roads are added. Travel time is the straight-line distance in whole minutes,
// and at least 1. Package weights are 1 to 10.
GeneratedCity generate_city(std::uint32_t seed, int nodes, int orders);

// Writes both files. The order file is empty when orders is 0.
void write_generated_city(const GeneratedCity& city, const std::string& map_path,
                          const std::string& orders_path);

}  // namespace delivery
