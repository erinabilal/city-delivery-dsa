#include "doctest.h"

#include "samples.hpp"
#include "simulation.hpp"

#include <stdexcept>
#include <string>
#include <vector>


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

// find one truck report by id.
delivery::TruckReport truck(const delivery::Simulation& sim, int id) {
    for (const delivery::TruckReport& report : sim.reports()) {
        if (report.id == id) {
            return report;
        }
    }
    throw runtime_error("missing truck");
}

// step the simulation until the clock reaches target.
void advance(delivery::Simulation& sim, int target) {
    while (sim.time() < target) {
        sim.step();
    }
}

}  // namespace

// a truck rejects a non-positive capacity and an overweight package.
TEST_CASE("a truck rejects a non-positive capacity and an overweight package") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    CHECK(thrown_message([&] { sim.add_truck(0); }).find("positive") != string::npos);
    CHECK(sim.truck_count() == 0);
    CHECK(thrown_message([&] { sim.accept_order("Ada", "Bob", 1, 0, 1); }).find("weight") !=
          string::npos);
    CHECK(sim.orders().order_count() == 0);

    sim.add_truck(5);
    sim.add_truck(4);
    CHECK(thrown_message([&] { sim.accept_order("Ada", "Bob", 6, 0, 1); }).find("weight") !=
          string::npos);
    CHECK(sim.orders().order_count() == 0);
    CHECK(sim.accept_order("Cara", "Dan", 5, 0, 1) == 1);
    CHECK(sim.accept_order("Eve", "Finn", 4, 1, 6) == 2);
}

// nearest neighbour routes start and end at the depot.
TEST_CASE("nearest neighbour routes start and end at the depot") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(10);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 1) == 1);
    sim.dispatch();

    const delivery::TruckReport only = truck(sim, 1);
    CHECK(only.stops == vector<int>{0, 1, 0});
    CHECK(only.path == vector<int>{0, 1, 0});
    CHECK(only.cost == 8);
    CHECK(only.on_road);
    CHECK(only.location == 0);
    CHECK(only.load_weight == 1);
    CHECK(only.packages_top_to_bottom == vector<int>{1});
    CHECK(sim.orders().find(1)->state == delivery::PackageState::InTransit);
    CHECK(sim.orders().find(1)->in_transit_at == 0);
    CHECK(sim.cached_sources() == 2);

    advance(sim, 1);
    CHECK(truck(sim, 1).location == 0);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::InTransit);

    advance(sim, 4);
    CHECK(sim.time() == 4);
    CHECK(truck(sim, 1).location == 1);
    CHECK(truck(sim, 1).load_weight == 0);
    CHECK(truck(sim, 1).packages_top_to_bottom.empty());
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Delivered);
    CHECK(sim.orders().find(1)->delivered_at == 4);

    advance(sim, 8);
    CHECK(truck(sim, 1).location == 0);
    CHECK_FALSE(truck(sim, 1).on_road);
    CHECK(truck(sim, 1).cost == 8);
}

// capacity keeps a heavier next order for another truck.
TEST_CASE("capacity keeps a heavier next order for another truck") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Normal", "A", 5, 0, 6) == 1);
    CHECK(sim.accept_order("Express", "B", 5, 2, 1) == 2);
    sim.dispatch();

    CHECK(truck(sim, 1).stops == vector<int>{0, 1, 0});
    CHECK(truck(sim, 1).cost == 8);
    CHECK(truck(sim, 1).packages_top_to_bottom == vector<int>{2});
    CHECK(sim.orders().find(2)->state == delivery::PackageState::InTransit);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Pending);
    CHECK(sim.orders().normal_waiting() == 1);

    sim.add_truck(5);
    sim.dispatch();
    CHECK(truck(sim, 2).stops == vector<int>{0, 6, 0});
    CHECK(truck(sim, 2).path == vector<int>{0, 7, 6, 7, 0});
    CHECK(truck(sim, 2).cost == 16);
    CHECK(truck(sim, 2).packages_top_to_bottom == vector<int>{1});
    CHECK(sim.orders().normal_waiting() == 0);
}

// a truck doesn't skip an order that doesn't fit its remaining space.
TEST_CASE("a truck does not skip an order that does not fit its remaining space") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(9);
    CHECK(sim.accept_order("Big", "A", 6, 5, 1) == 1);
    CHECK(sim.accept_order("Next", "B", 4, 1, 6) == 2);
    CHECK(sim.accept_order("Small", "C", 3, 0, 7) == 3);
    sim.dispatch();

    CHECK(truck(sim, 1).packages_top_to_bottom == vector<int>{1});
    CHECK(sim.orders().express_waiting() == 1);
    CHECK(sim.orders().normal_waiting() == 1);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Pending);
    CHECK(sim.orders().find(3)->state == delivery::PackageState::Pending);
}

// two stops are ordered by nearest neighbour and the stack matches.
TEST_CASE("two stops are ordered by nearest neighbour and the stack matches") {
    delivery::Simulation west(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    west.add_truck(10);
    CHECK(west.accept_order("Far", "A", 1, 0, 3) == 1);
    CHECK(west.accept_order("Near", "B", 1, 0, 7) == 2);
    west.dispatch();
    CHECK(truck(west, 1).stops == vector<int>{0, 7, 3, 0});
    CHECK(truck(west, 1).path == vector<int>{0, 7, 6, 5, 2, 3, 2, 1, 0});
    CHECK(truck(west, 1).cost == 23);
    CHECK(truck(west, 1).packages_top_to_bottom == vector<int>{2, 1});
    CHECK(west.cached_sources() == 3);

    delivery::Simulation east(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    east.add_truck(10);
    CHECK(east.accept_order("Park", "A", 1, 0, 6) == 1);
    CHECK(east.accept_order("Airport", "B", 1, 0, 9) == 2);
    east.dispatch();
    CHECK(truck(east, 1).stops == vector<int>{0, 6, 9, 0});
    CHECK(truck(east, 1).path == vector<int>{0, 7, 6, 8, 9, 8, 5, 2, 1, 0});
    CHECK(truck(east, 1).cost == 31);
    CHECK(truck(east, 1).packages_top_to_bottom == vector<int>{1, 2});
}

// packages for the same corner share one stop.
TEST_CASE("packages for the same corner share one stop") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(10);
    CHECK(sim.accept_order("Ada", "Bob", 2, 0, 1) == 1);
    CHECK(sim.accept_order("Cara", "Dan", 3, 0, 1) == 2);
    sim.dispatch();
    CHECK(truck(sim, 1).stops == vector<int>{0, 1, 0});
    CHECK(truck(sim, 1).packages_top_to_bottom == vector<int>{1, 2});
    CHECK(truck(sim, 1).load_weight == 5);
    advance(sim, 4);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Delivered);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Delivered);
    CHECK(sim.orders().find(1)->delivered_at == 4);
    CHECK(sim.orders().find(2)->delivered_at == 4);
    CHECK(truck(sim, 1).packages_top_to_bottom.empty());
    CHECK(truck(sim, 1).load_weight == 0);
}

// an order accepted on the road is picked up at the depot without reordering the stack.
TEST_CASE("an order accepted on the road is picked up at the depot without reordering the stack") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(10);
    CHECK(sim.accept_order("First", "A", 1, 0, 1) == 1);
    sim.dispatch();
    CHECK(sim.cached_sources() == 2);
    sim.step();
    CHECK(sim.accept_order("Second", "B", 2, 0, 6) == 2);
    sim.dispatch();

    const delivery::TruckReport planned = truck(sim, 1);
    CHECK(planned.stops == vector<int>{0, 1, 0, 6, 0});
    CHECK(planned.path == vector<int>{0, 1, 0, 7, 6, 7, 0});
    CHECK(planned.cost == 24);
    CHECK(planned.packages_top_to_bottom == vector<int>{1, 2});
    CHECK(sim.orders().find(1)->state == delivery::PackageState::InTransit);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Pending);
    CHECK(sim.cached_sources() == 3);

    advance(sim, 4);
    CHECK(truck(sim, 1).location == 1);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Delivered);
    CHECK(sim.orders().find(1)->delivered_at == 4);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Pending);
    CHECK(truck(sim, 1).packages_top_to_bottom == vector<int>{2});

    advance(sim, 8);
    CHECK(truck(sim, 1).location == 0);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::InTransit);
    CHECK(sim.orders().find(2)->in_transit_at == 8);
    CHECK(truck(sim, 1).load_weight == 2);

    advance(sim, 14);
    CHECK(truck(sim, 1).location == 7);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::InTransit);

    advance(sim, 16);
    CHECK(truck(sim, 1).location == 6);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Delivered);
    CHECK(sim.orders().find(2)->delivered_at == 16);
    CHECK(truck(sim, 1).load_weight == 0);

    advance(sim, 24);
    CHECK(truck(sim, 1).location == 0);
    CHECK_FALSE(truck(sim, 1).on_road);
    CHECK(truck(sim, 1).cost == 24);
}

// a closed road found while building a route puts the order back.
TEST_CASE("a closed road found while building a route puts the order back") {
    delivery::Simulation sim(delivery::CityGraph::from_text("2 1\n"
                                                           "0 0 0 Depot\n"
                                                           "1 1 0 Shop\n"
                                                           "0 1 4\n"),
                             0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 1) == 1);
    sim.city().set_road_open(0, 1, false);
    CHECK(thrown_message([&] { sim.dispatch(); }).find("No route") != string::npos);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Pending);
    CHECK(sim.orders().normal_waiting() == 1);
    CHECK_FALSE(truck(sim, 1).on_road);
    CHECK(truck(sim, 1).stops.empty());
}

// a second order on the road waits under the first added package.
TEST_CASE("a second order on the road waits under the first added package") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(10);
    CHECK(sim.accept_order("First", "A", 1, 0, 1) == 1);
    sim.dispatch();
    sim.step();
    CHECK(sim.accept_order("Second", "B", 1, 0, 6) == 2);
    sim.dispatch();
    CHECK(sim.accept_order("Third", "C", 1, 0, 7) == 3);
    sim.dispatch();

    CHECK(truck(sim, 1).stops == vector<int>{0, 1, 0, 6, 0, 7, 0});
    CHECK(truck(sim, 1).path == vector<int>{0, 1, 0, 7, 6, 7, 0, 7, 0});
    CHECK(truck(sim, 1).cost == 36);
    CHECK(truck(sim, 1).packages_top_to_bottom == vector<int>{1, 2, 3});
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Pending);
    CHECK(sim.orders().find(3)->state == delivery::PackageState::Pending);

    advance(sim, 8);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::InTransit);
    CHECK(sim.orders().find(2)->in_transit_at == 8);
    CHECK(sim.orders().find(3)->state == delivery::PackageState::Pending);

    advance(sim, 16);
    CHECK(sim.orders().find(2)->state == delivery::PackageState::Delivered);
    CHECK(truck(sim, 1).packages_top_to_bottom == vector<int>{3});

    advance(sim, 24);
    CHECK(truck(sim, 1).location == 0);
    CHECK(sim.orders().find(3)->state == delivery::PackageState::InTransit);
    CHECK(sim.orders().find(3)->in_transit_at == 24);

    advance(sim, 30);
    CHECK(truck(sim, 1).location == 7);
    CHECK(sim.orders().find(3)->state == delivery::PackageState::Delivered);
    CHECK(sim.orders().find(3)->delivered_at == 30);

    advance(sim, 36);
    CHECK(truck(sim, 1).location == 0);
    CHECK_FALSE(truck(sim, 1).on_road);
    CHECK(truck(sim, 1).cost == 36);
}

// one step along the first road reports how far the truck has gone.
TEST_CASE("one step along the first road reports how far the truck has gone") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(10);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 1) == 1);
    sim.dispatch();
    sim.step();

    const delivery::TruckReport report = truck(sim, 1);
    CHECK(report.location == 0);
    CHECK(report.toward == 1);
    CHECK(report.edge_time == 4);
    CHECK(report.edge_left == 3);
    CHECK(report.on_road);
}
