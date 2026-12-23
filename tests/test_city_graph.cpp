#include "doctest.h"

#include "city_graph.hpp"
#include "samples.hpp"

#include <limits>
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

// add up road times along a path.
long long walked_time(const delivery::CityGraph& graph, const vector<int>& nodes) {
    long long sum = 0;
    for (size_t i = 1; i < nodes.size(); ++i) {
        sum += graph.road_time(nodes[i - 1], nodes[i]);
    }
    return sum;
}

// check dijkstra distance, path, reachability, and walked time.
void expect_route(const delivery::CityGraph& graph, int source, int target, long long distance,
                  const vector<int>& nodes) {
    const delivery::Route route = graph.dijkstra(source, target);
    CHECK(route.found);
    CHECK(route.distance == distance);
    CHECK(route.nodes == nodes);
    CHECK(graph.bfs_reachable(source, target));
    CHECK(walked_time(graph, nodes) == distance);
}

}  // namespace

// hand-checked against the demo map in samples.hpp. times:
// 0-1 4, 1-2 3, 2-3 2, 3-4 5, 0-7 6, 7-6 2, 6-5 3, 5-4 5,
// 1-6 5, 2-5 1, 6-8 5, 5-8 4, 8-9 3, 4-9 8, 7-8 9.
// from the depot the unique shortest routes are:
// 1: 4   0-1
// 2: 7   0-1-2
// 3: 9   0-1-2-3
// 4: 13  0-1-2-5-4     (0-1-2-3-4 is 14)
// 5: 8   0-1-2-5       (0-7-6-5 is 11)
// 6: 8   0-7-6         (0-1-6 is 9)
// 7: 6   0-7
// 8: 12  0-1-2-5-8     (0-7-6-8 is 13)
// 9: 15  0-1-2-5-8-9   (0-1-2-5-4-9 is 21)
TEST_CASE("demo map loads and matches the hand-worked depot routes") {
    const delivery::CityGraph graph = delivery::CityGraph::from_text(delivery::kDemoMap);
    CHECK(graph.node_count() == 10);
    CHECK(graph.road_count() == 15);
    CHECK(graph.node(0).name == "Depot");
    CHECK(graph.node(0).x == 0);
    CHECK(graph.node(0).y == 0);
    CHECK(graph.node(1).name == "Old Town");
    CHECK(graph.node(9).name == "Airport");
    CHECK(graph.node(4).x == 6);
    CHECK(graph.node(4).y == 2);
    CHECK(graph.road_time(0, 1) == 4);
    CHECK(graph.road_time(1, 0) == 4);
    CHECK(graph.roads_from(0).size() == 2);

    expect_route(graph, 0, 0, 0, {0});
    expect_route(graph, 0, 1, 4, {0, 1});
    expect_route(graph, 0, 2, 7, {0, 1, 2});
    expect_route(graph, 0, 3, 9, {0, 1, 2, 3});
    expect_route(graph, 0, 4, 13, {0, 1, 2, 5, 4});
    expect_route(graph, 0, 5, 8, {0, 1, 2, 5});
    expect_route(graph, 0, 6, 8, {0, 7, 6});
    expect_route(graph, 0, 7, 6, {0, 7});
    expect_route(graph, 0, 8, 12, {0, 1, 2, 5, 8});
    expect_route(graph, 0, 9, 15, {0, 1, 2, 5, 8, 9});

    expect_route(graph, 9, 0, 15, {9, 8, 5, 2, 1, 0});
    expect_route(graph, 6, 3, 6, {6, 5, 2, 3});
    expect_route(graph, 7, 9, 10, {7, 6, 8, 9});
    expect_route(graph, 4, 8, 9, {4, 5, 8});
    expect_route(graph, 4, 4, 0, {4});

    const delivery::ShortestMap from_depot = graph.dijkstra_from(0);
    const vector<long long> depot_dist = {0, 4, 7, 9, 13, 8, 8, 6, 12, 15};
    CHECK(from_depot.distance == depot_dist);
    CHECK(from_depot.parent[0] == -1);
    CHECK(from_depot.parent[6] == 7);

    const vector<vector<int>> zones = graph.dfs_zones();
    REQUIRE(zones.size() == 1);
    CHECK(zones[0] == vector<int>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
    CHECK(graph.bfs_reachable(0, 9));
}

// searches report an unreachable destination.
TEST_CASE("searches report an unreachable destination") {
    const char* text =
        "3 1\n"
        "0 0 0 Depot\n"
        "1 1 0 Market\n"
        "2 3 1 Quarry\n"
        "0 1 4\n";
    const delivery::CityGraph graph = delivery::CityGraph::from_text(text);
    CHECK_FALSE(graph.bfs_reachable(0, 2));
    CHECK_FALSE(graph.bfs_reachable(2, 1));
    CHECK(graph.bfs_reachable(0, 1));
    CHECK(graph.bfs_reachable(2, 2));

    const delivery::Route blocked = graph.dijkstra(0, 2);
    CHECK_FALSE(blocked.found);
    CHECK(blocked.nodes.empty());
    const delivery::ShortestMap from_depot = graph.dijkstra_from(0);
    CHECK(from_depot.distance[2] == numeric_limits<long long>::max());
    CHECK(from_depot.parent[2] == -1);
    CHECK(from_depot.distance[1] == 4);
    expect_route(graph, 0, 1, 4, {0, 1});

    const vector<vector<int>> zones = graph.dfs_zones();
    REQUIRE(zones.size() == 2);
    CHECK(zones[0] == vector<int>{0, 1});
    CHECK(zones[1] == vector<int>{2});
}

// closed roads are ignored and can be reopened.
TEST_CASE("closed roads are ignored and can be reopened") {
    delivery::CityGraph graph = delivery::CityGraph::from_text(delivery::kDemoMap);

    graph.set_road_open(0, 7, false);
    const auto closed_from_depot = [&] {
        for (const delivery::Road& road : graph.roads_from(0)) {
            if (road.to == 7) {
                return road.open;
            }
        }
        return true;
    };
    const auto closed_from_west = [&] {
        for (const delivery::Road& road : graph.roads_from(7)) {
            if (road.to == 0) {
                return road.open;
            }
        }
        return true;
    };
    CHECK_FALSE(closed_from_depot());
    CHECK_FALSE(closed_from_west());
    expect_route(graph, 0, 6, 9, {0, 1, 6});

    graph.set_road_open(7, 0, true);
    expect_route(graph, 0, 6, 8, {0, 7, 6});

    graph.set_road_open(2, 5, false);
    expect_route(graph, 0, 5, 11, {0, 7, 6, 5});
    CHECK(graph.bfs_reachable(0, 5));

    graph.set_road_open(8, 9, false);
    graph.set_road_open(4, 9, false);
    graph.set_road_open(2, 3, false);
    graph.set_road_open(3, 4, false);
    CHECK_FALSE(graph.bfs_reachable(0, 9));
    CHECK_FALSE(graph.bfs_reachable(0, 3));
    CHECK_FALSE(graph.dijkstra(0, 9).found);
    CHECK_FALSE(graph.dijkstra(0, 3).found);

    const vector<vector<int>> split = graph.dfs_zones();
    REQUIRE(split.size() == 3);
    CHECK(split[0] == vector<int>{0, 1, 2, 4, 5, 6, 7, 8});
    CHECK(split[1] == vector<int>{3});
    CHECK(split[2] == vector<int>{9});

    graph.set_road_open(8, 9, true);
    graph.set_road_open(4, 9, true);
    graph.set_road_open(2, 3, true);
    graph.set_road_open(3, 4, true);
    graph.set_road_open(2, 5, true);
    CHECK(graph.dfs_zones().size() == 1);
    expect_route(graph, 0, 9, 15, {0, 1, 2, 5, 8, 9});
}

// map text is rejected with a clear error.
TEST_CASE("map text is rejected with a clear error") {
    CHECK(thrown_message([] { delivery::CityGraph::from_text(""); }).find("empty") != string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_text("abc"); }).find("expected N and M") !=
          string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_text("-1 0"); }).find("zero or positive") !=
          string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_text("1 0\n"); }).find("reading nodes") !=
          string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_text("1 1\n0 0 0\n"); }).find("name is empty") !=
          string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_text("1 1\n0 0 0 Depot\n"); }).find("reading roads") !=
          string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 1\n0 0 0 A\n1 1 1 B\n0 1 0\n");
          }).find("positive") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 1\n0 0 0 A\n1 1 1 B\n0 1 -4\n");
          }).find("positive") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 1\n0 0 0 A\n1 1 1 B\n0 1 1.5\n");
          }).find("integers") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 1\n0 0 0 A\n0 2 2 Dup\n0 1 1\n");
          }).find("duplicate node id 0") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 1\n0 0 0 A\n2 1 1 B\n0 1 1\n");
          }).find("outside") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("1 1\n0 0 0 A\n0 0 1\n");
          }).find("itself") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 2\n0 0 0 A\n1 1 1 B\n0 1 1\n1 0 2\n");
          }).find("listed twice") != string::npos);
    CHECK(thrown_message([] {
              delivery::CityGraph::from_text("2 1\n0 0 0 A\n1 1 1 B\n0 3 1\n");
          }).find("endpoint") != string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_text("1 0\n0 0 0 Depot\nleftover\n"); })
              .find("extra data") != string::npos);
    CHECK(thrown_message([] { delivery::CityGraph::from_file("data/no_such_map.txt"); }).find("Cannot open") !=
          string::npos);

    delivery::CityGraph graph = delivery::CityGraph::from_text("1 0\r\n0 1.5 2 Depot\r\n");
    CHECK(graph.node(0).name == "Depot");
    CHECK(graph.node(0).x == 1.5);
    CHECK(graph.road_count() == 0);
    CHECK_THROWS_AS(graph.node(3), out_of_range);
    CHECK_THROWS_AS(graph.dijkstra(0, 4), out_of_range);
    CHECK(thrown_message([&] { graph.set_road_open(0, 0, false); }).find("No road") != string::npos);
}
