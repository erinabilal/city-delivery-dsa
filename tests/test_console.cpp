#include "doctest.h"

#include "city_graph.hpp"
#include "console.hpp"
#include "samples.hpp"

#include <fstream>
#include <sstream>
#include <string>

namespace {

std::string run_script(const std::string& script) {
    std::istringstream in(script);
    std::ostringstream out;
    delivery::Console console(in, out);
    console.run();
    return out.str();
}

}  // namespace

TEST_CASE("the menu loads the demo city and finishes every delivery") {
    const std::string map_path = std::string(DELIVERY_GENERATED_DIR) + "/cli_demo_map.txt";
    const std::string orders_path = std::string(DELIVERY_GENERATED_DIR) + "/cli_demo_orders.txt";
    {
        std::ofstream map(map_path);
        map << delivery::kDemoMap;
        std::ofstream orders(orders_path);
        orders << delivery::kDemoOrders;
    }
    const std::string log_path = std::string(DELIVERY_GENERATED_DIR) + "/cli_log.csv";
    const std::string script = std::string("2\nabc\n1\n") + map_path + "\n0\n2\n10\n4\n" +
                               orders_path +
                               "\n9\n5\n8\n7\n10\n4\n11\n12\n" + log_path + "\n0\n";
    const std::string out = run_script(script);

    CHECK(out.find("Load a map first.") != std::string::npos);
    CHECK(out.find("Unknown command.") != std::string::npos);
    CHECK(out.find("Loaded 10 corners. Depot 0 (Depot).") != std::string::npos);
    CHECK(out.find("Loaded 5 orders.") != std::string::npos);
    CHECK(out.find("1  Ada -> Bob  weight 2  priority 0  dest 3  Pending") != std::string::npos);
    CHECK(out.find("Dispatched. Waiting express 0, normal 1.") != std::string::npos);
    CHECK(out.find("Truck 1") != std::string::npos);
    CHECK(out.find("driving") != std::string::npos);
    CHECK(out.find("Delivered 5, in transit 0, pending 0.") != std::string::npos);
    CHECK(out.find("4  Gina -> Hank  weight 1  priority 5  dest 4  Delivered  created 0  in transit 0") !=
          std::string::npos);
    CHECK(out.find("Accepted") != std::string::npos);
    CHECK(out.find("Goodbye.") != std::string::npos);

    std::ifstream log(log_path);
    REQUIRE(log);
    std::stringstream buffer;
    buffer << log.rdbuf();
    const std::string saved = buffer.str();
    CHECK(saved.find("time,tracking_id,event,note") != std::string::npos);
    CHECK(saved.find("4,Accepted,express") != std::string::npos);
    CHECK(saved.find(",Delivered,delivered") != std::string::npos);
}

TEST_CASE("the menu can write a generated city without loading it") {
    const std::string map_path = std::string(DELIVERY_GENERATED_DIR) + "/cli_gen_map.txt";
    const std::string orders_path = std::string(DELIVERY_GENERATED_DIR) + "/cli_gen_orders.txt";
    const std::string script = std::string("13\n7\n50\n4\n") + map_path + "\n" + orders_path + "\n0\n0\n";
    const std::string out = run_script(script);
    CHECK(out.find("Wrote 50 nodes,") != std::string::npos);
    CHECK(out.find("4 orders.") != std::string::npos);
    CHECK(out.find("Goodbye.") != std::string::npos);

    const delivery::CityGraph city = delivery::CityGraph::from_file(map_path);
    CHECK(city.node_count() == 50);
    CHECK(city.node(0).name == "Depot");
    const std::vector<std::vector<int>> zones = city.dfs_zones();
    REQUIRE(zones.size() == 1);
    CHECK(zones[0].size() == 50);

    std::ifstream orders(orders_path);
    REQUIRE(orders);
    int lines = 0;
    std::string line;
    while (std::getline(orders, line)) {
        if (!line.empty()) {
            ++lines;
        }
    }
    CHECK(lines == 4);
}
