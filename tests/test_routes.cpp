#include "doctest.h"

#include "simulation.hpp"

#include <algorithm>
#include <string>
#include <vector>


using namespace std;
namespace {

// manhattan distances on these corners. nearest neighbour costs 80.
// 2-opt reverses the tail and costs 64. every direct edge is a shortest path.
const char* kSwap = "6 15\n"
                    "0 0 0 Depot\n"
                    "1 3 15 North\n"
                    "2 0 12 West\n"
                    "3 13 19 East\n"
                    "4 0 14 South\n"
                    "5 8 7 Centre\n"
                    "0 1 18\n"
                    "0 2 12\n"
                    "0 3 32\n"
                    "0 4 14\n"
                    "0 5 15\n"
                    "1 2 6\n"
                    "1 3 14\n"
                    "1 4 4\n"
                    "1 5 13\n"
                    "2 3 20\n"
                    "2 4 2\n"
                    "2 5 13\n"
                    "3 4 18\n"
                    "3 5 17\n"
                    "4 5 15\n";

// true if every stop appears once, ignoring the depot ends.
bool once_each(const vector<int>& stops) {
    vector<int> body;
    for (size_t i = 1; i + 1 < stops.size(); ++i) {
        body.push_back(stops[i]);
    }
    sort(body.begin(), body.end());
    return body == vector<int>{1, 2, 3, 4, 5};
}

}  // namespace

// 2-opt is never longer than nearest neighbour and visits each stop once.
TEST_CASE("2-opt is never longer than nearest neighbour and visits each stop once") {
    delivery::Simulation sim(delivery::CityGraph::from_text(kSwap), 0);
    sim.add_truck(10);
    CHECK(sim.accept_order("A", "B", 1, 0, 1) == 1);
    CHECK(sim.accept_order("C", "D", 1, 0, 2) == 2);
    CHECK(sim.accept_order("E", "F", 1, 0, 3) == 3);
    CHECK(sim.accept_order("G", "H", 1, 0, 4) == 4);
    CHECK(sim.accept_order("I", "J", 1, 0, 5) == 5);
    sim.set_route_method(delivery::RouteMethod::NearestNeighbour);
    sim.dispatch();

    const delivery::RouteComparison& both = sim.comparison();
    CHECK(both.ready);
    CHECK(both.two_opt.cost <= both.nearest.cost);
    CHECK(both.two_opt.cost < both.nearest.cost);
    CHECK(once_each(both.nearest.stops));
    CHECK(once_each(both.two_opt.stops));
    CHECK(both.nearest.stops.front() == 0);
    CHECK(both.nearest.stops.back() == 0);
    CHECK(both.two_opt.stops.front() == 0);
    CHECK(both.two_opt.stops.back() == 0);
    CHECK(both.nearest.milliseconds >= 0);
    CHECK(both.two_opt.milliseconds >= 0);

    delivery::Simulation other(delivery::CityGraph::from_text(kSwap), 0);
    other.add_truck(10);
    other.accept_order("A", "B", 1, 0, 1);
    other.accept_order("C", "D", 1, 0, 2);
    other.accept_order("E", "F", 1, 0, 3);
    other.accept_order("G", "H", 1, 0, 4);
    other.accept_order("I", "J", 1, 0, 5);
    other.set_route_method(delivery::RouteMethod::TwoOpt);
    other.dispatch();
    CHECK(other.reports()[0].cost == both.two_opt.cost);
    CHECK(other.reports()[0].stops == both.two_opt.stops);
}
