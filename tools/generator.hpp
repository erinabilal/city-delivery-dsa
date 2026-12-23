#pragma once

#include <cstdint>
#include <string>


using namespace std;
namespace delivery {

// a city file and an order file produced from one seed.
// the same seed, node count, and order count always rebuild these strings.
struct GeneratedCity {
    string map_text;
    string orders_text;
    int nodes = 0;
    int roads = 0;
    int orders = 0;
};

// build a connected city from a seed. duplicate roads get rejected.
// nodes must be 50 to 10000. orders must be 0 to 100000.
// node 0 is the depot. a spanning tree keeps the city connected, then extra
// roads are added. travel time is the straight-line distance in whole minutes,
// and at least 1. package weights are 1 to 10.
GeneratedCity generate_city(uint32_t seed, int nodes, int orders);

// write both files. the order file is empty when orders is 0.
void write_generated_city(const GeneratedCity& city, const string& map_path,
                          const string& orders_path);

}  // namespace delivery
