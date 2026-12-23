#include "doctest.h"

#include "city_graph.hpp"
#include "generator.hpp"
#include "simulation.hpp"

#include <fstream>
#include <stdexcept>
#include <string>


using namespace std;
namespace {

// run something and return the exception text.
template <typename F>
string thrown_message(F&& fn) {
    try {
        fn();
    } catch (const exception& ex) {
        return ex.what();
    }
    return {};
}

}  // namespace

// the same seed rebuilds the same city, and a new seed builds a different one.
TEST_CASE("the same seed rebuilds the same city and a new seed does not") {
    const delivery::GeneratedCity first = delivery::generate_city(7, 50, 20);
    const delivery::GeneratedCity second = delivery::generate_city(7, 50, 20);
    const delivery::GeneratedCity other = delivery::generate_city(8, 50, 20);
    CHECK(first.map_text == second.map_text);
    CHECK(first.orders_text == second.orders_text);
    CHECK(first.nodes == 50);
    CHECK(first.orders == 20);
    CHECK(first.roads >= 49);
    CHECK(first.map_text != other.map_text);

    const delivery::CityGraph city = delivery::CityGraph::from_text(first.map_text);
    CHECK(city.node_count() == 50);
    CHECK(city.road_count() == first.roads);
    CHECK(city.node(0).name == "Depot");
    const vector<vector<int>> zones = city.dfs_zones();
    REQUIRE(zones.size() == 1);
    CHECK(zones[0].size() == 50);
    CHECK(city.bfs_reachable(0, 49));

    delivery::Simulation sim(delivery::CityGraph::from_text(first.map_text), 0);
    sim.add_truck(10);
    sim.load_orders_text(first.orders_text);
    CHECK(sim.orders().order_count() == 20);
    for (int id = 1; id <= 20; ++id) {
        const delivery::Order* order = sim.orders().find(id);
        REQUIRE(order != nullptr);
        CHECK(order->weight >= 1);
        CHECK(order->weight <= 10);
        CHECK(order->destination >= 1);
        CHECK(order->destination < 50);
    }
}

// generated files load back as the same city.
TEST_CASE("generated files load back as the same city") {
    const delivery::GeneratedCity city = delivery::generate_city(11, 50, 0);
    CHECK(city.orders_text.empty());
    const string map_path = string(DELIVERY_GENERATED_DIR) + "/seed11_map.txt";
    const string orders_path = string(DELIVERY_GENERATED_DIR) + "/seed11_orders.txt";
    delivery::write_generated_city(city, map_path, orders_path);

    const delivery::CityGraph loaded = delivery::CityGraph::from_file(map_path);
    CHECK(loaded.node_count() == 50);
    CHECK(loaded.road_count() == city.roads);
    CHECK(loaded.node(1).name == "Corner 1");

    ifstream orders(orders_path);
    REQUIRE(orders);
    string contents;
    getline(orders, contents);
    CHECK(contents.empty());
}

// a generated city of 10000 corners stays connected.
TEST_CASE("a generated city of 10000 corners stays connected") {
    const delivery::GeneratedCity city = delivery::generate_city(3, 10000, 0);
    CHECK(city.nodes == 10000);
    CHECK(city.roads >= 9999);
    const delivery::CityGraph graph = delivery::CityGraph::from_text(city.map_text);
    CHECK(graph.node_count() == 10000);
    CHECK(graph.road_count() == city.roads);
    CHECK(graph.bfs_reachable(0, 9999));
    const vector<vector<int>> zones = graph.dfs_zones();
    REQUIRE(zones.size() == 1);
    CHECK(zones[0].size() == 10000);
}

// the generator rejects counts outside its range.
TEST_CASE("the generator rejects counts outside its range") {
    CHECK(thrown_message([] { delivery::generate_city(1, 49, 0); }).find("50") != string::npos);
    CHECK(thrown_message([] { delivery::generate_city(1, 10001, 0); }).find("10000") !=
          string::npos);
    CHECK(thrown_message([] { delivery::generate_city(1, 50, -1); }).find("0") != string::npos);
}

// loading orders refuses an overweight line before storing any.
TEST_CASE("loading orders refuses an overweight line before storing any") {
    delivery::Simulation sim(delivery::CityGraph::from_text("2 1\n"
                                                           "0 0 0 Depot\n"
                                                           "1 1 0 Shop\n"
                                                           "0 1 4\n"),
                             0);
    sim.add_truck(5);
    const string message = thrown_message([&] {
        sim.load_orders_text("Ada,Bob,6,0,1\nCara,Dan,1,0,1\n");
    });
    CHECK(message.find("No truck can carry this weight") != string::npos);
    CHECK(sim.orders().order_count() == 0);
    sim.load_orders_text("Cara,Dan,5,0,1\n");
    CHECK(sim.orders().order_count() == 1);
}
