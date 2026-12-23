#include "generator.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>


using namespace std;
namespace {

// parse a signed integer argument.
bool parse_i32(const string& text, int& value) {
    if (text.empty()) {
        return false;
    }
    size_t index = 0;
    if (text[0] == '+' || text[0] == '-') {
        index = 1;
        if (text.size() == 1) {
            return false;
        }
    }
    for (size_t i = index; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
    }
    try {
        const long parsed = stol(text);
        if (parsed < -2147483647L - 1L || parsed > 2147483647L) {
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    } catch (const exception&) {
        return false;
    }
}

// parse an unsigned seed argument.
bool parse_u32(const string& text, uint32_t& value) {
    if (text.empty()) {
        return false;
    }
    for (char ch : text) {
        if (ch < '0' || ch > '9') {
            return false;
        }
    }
    try {
        const unsigned long parsed = stoul(text);
        if (parsed > 4294967295UL) {
            return false;
        }
        value = static_cast<uint32_t>(parsed);
        return true;
    } catch (const exception&) {
        return false;
    }
}

}  // namespace

// generate a city from command-line arguments.
int main(int argc, char** argv) {
    if (argc != 6) {
        cerr << "Usage: generate_city <seed> <nodes> <orders> <map-file> <orders-file>\n"
                  << "Nodes are 50 to 10000. Orders are 0 to 100000.\n"
                  << "The same seed writes the same city.\n";
        return 2;
    }
    try {
        uint32_t seed = 0;
        int nodes = 0;
        int orders = 0;
        if (!parse_u32(argv[1], seed) || !parse_i32(argv[2], nodes) || !parse_i32(argv[3], orders)) {
            throw runtime_error("Seed, nodes, and orders must be whole numbers");
        }
        const delivery::GeneratedCity city = delivery::generate_city(seed, nodes, orders);
        delivery::write_generated_city(city, argv[4], argv[5]);
        cout << city.nodes << " nodes, " << city.roads << " roads, " << city.orders
                  << " orders\n";
        return 0;
    } catch (const exception& ex) {
        cerr << ex.what() << '\n';
        return 1;
    }
}
