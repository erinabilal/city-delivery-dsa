#include "doctest.h"

#include "simulation.hpp"

#include <string>


using namespace std;
namespace {

const char* kLine = "3 2\n"
                    "0 0 0 Depot\n"
                    "1 1 0 Shop\n"
                    "2 2 0 Yard\n"
                    "0 1 4\n"
                    "1 2 1\n";

const char* kBypass = "4 4\n"
                      "0 0 0 Depot\n"
                      "1 1 0 Shop\n"
                      "2 2 0 Yard\n"
                      "3 0 1 Side\n"
                      "0 1 4\n"
                      "1 2 1\n"
                      "0 3 10\n"
                      "3 2 10\n";

// find one truck report by id.
delivery::TruckReport truck(const delivery::Simulation& sim, int id) {
    for (const delivery::TruckReport& report : sim.reports()) {
        if (report.id == id) {
            return report;
        }
    }
    return {};
}

// true if the log mentions a reroute.
bool logged_reroute(const delivery::Simulation& sim) {
    for (const delivery::LogEntry& entry : sim.orders().log()) {
        if (entry.kind == delivery::LogKind::Rerouted && entry.note.find("cost ") != string::npos &&
            entry.note.find(" to ") != string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

// a closure ahead of the truck sends it around the blocked road.
TEST_CASE("a closure ahead of the truck sends it around the blocked road") {
    delivery::Simulation sim(delivery::CityGraph::from_text(kBypass), 0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 2) == 1);
    sim.dispatch();
    sim.step();
    const delivery::TruckReport before = truck(sim, 1);
    CHECK(before.toward == 1);
    CHECK(before.edge_left == 3);
    const long long old_cost = before.cost;

    sim.set_road_open(1, 2, false);
    const delivery::TruckReport mid = truck(sim, 1);
    CHECK(mid.toward == 1);
    CHECK(mid.edge_left == 3);
    CHECK(mid.cost != old_cost);
    CHECK(logged_reroute(sim));

    sim.step();
    sim.step();
    sim.step();
    CHECK(truck(sim, 1).location == 1);
    bool uses_side = false;
    const vector<int> path = truck(sim, 1).path;
    for (size_t i = 1; i < path.size(); ++i) {
        if ((path[i - 1] == 0 && path[i] == 3) || (path[i - 1] == 3 && path[i] == 2) ||
            (path[i - 1] == 3 && path[i] == 0)) {
            uses_side = true;
        }
        const bool closed_forward = path[i - 1] == 1 && path[i] == 2;
        const bool closed_back = path[i - 1] == 2 && path[i] == 1;
        CHECK_FALSE(closed_forward);
        CHECK_FALSE(closed_back);
    }
    CHECK(uses_side);
}

// a truck already on a closing road finishes that road.
TEST_CASE("a truck already on a closing road finishes that road") {
    delivery::Simulation sim(delivery::CityGraph::from_text(kBypass), 0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 1) == 1);
    sim.dispatch();
    sim.step();
    sim.set_road_open(0, 1, false);
    CHECK(truck(sim, 1).toward == 1);
    CHECK(truck(sim, 1).edge_left == 3);

    sim.step();
    sim.step();
    sim.step();
    CHECK(truck(sim, 1).location == 1);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Delivered);

    const vector<int> path = truck(sim, 1).path;
    REQUIRE(path.size() >= 2);
    CHECK(path[0] == 0);
    CHECK(path[1] == 1);
    for (size_t i = 2; i < path.size(); ++i) {
        const bool out_edge = path[i - 1] == 0 && path[i] == 1;
        const bool back_edge = path[i - 1] == 1 && path[i] == 0;
        CHECK_FALSE(out_edge);
        CHECK_FALSE(back_edge);
    }
}

// a stop cut off by a closure goes back to pending and the truck goes home.
TEST_CASE("a stop cut off by a closure goes back to pending and the truck goes home") {
    delivery::Simulation sim(delivery::CityGraph::from_text(kLine), 0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 2) == 1);
    sim.dispatch();
    sim.step();
    sim.set_road_open(1, 2, false);

    CHECK(sim.orders().find(1)->state == delivery::PackageState::Pending);
    CHECK(sim.orders().normal_waiting() == 1);

    for (int i = 0; i < 20 && truck(sim, 1).on_road; ++i) {
        sim.step();
    }
    CHECK(truck(sim, 1).location == 0);
    CHECK_FALSE(truck(sim, 1).on_road);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Pending);
}

// closing a road the truck will not use leaves the package in transit.
TEST_CASE("closing a road the truck will not use leaves the package in transit") {
    delivery::Simulation sim(delivery::CityGraph::from_text(kBypass), 0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 1) == 1);
    sim.dispatch();
    const long long cost = truck(sim, 1).cost;
    sim.set_road_open(0, 3, false);
    CHECK(sim.orders().find(1)->state == delivery::PackageState::InTransit);
    CHECK(truck(sim, 1).cost == cost);
    CHECK_FALSE(truck(sim, 1).waiting);
}

// reopening the road lets a waiting truck move again.
TEST_CASE("reopening the road lets a waiting truck move again") {
    delivery::Simulation sim(delivery::CityGraph::from_text(kLine), 0);
    sim.add_truck(5);
    CHECK(sim.accept_order("Ada", "Bob", 1, 0, 1) == 1);
    sim.dispatch();
    sim.step();
    sim.set_road_open(0, 1, false);
    sim.step();
    sim.step();
    sim.step();
    CHECK(sim.orders().find(1)->state == delivery::PackageState::Delivered);
    CHECK(truck(sim, 1).waiting);
    CHECK(truck(sim, 1).location == 1);

    const int time_while_waiting = sim.time();
    sim.step();
    CHECK(sim.time() == time_while_waiting + 1);
    CHECK(truck(sim, 1).location == 1);

    sim.set_road_open(0, 1, true);
    CHECK_FALSE(truck(sim, 1).waiting);
    for (int i = 0; i < 10 && truck(sim, 1).on_road; ++i) {
        sim.step();
    }
    CHECK(truck(sim, 1).location == 0);
    CHECK_FALSE(truck(sim, 1).on_road);
}
