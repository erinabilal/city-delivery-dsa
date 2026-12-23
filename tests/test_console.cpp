#include "doctest.h"

#include "city_graph.hpp"
#include "console.hpp"
#include "samples.hpp"

#include <fstream>
#include <sstream>
#include <string>


using namespace std;
namespace {

// feed a script to the console and capture the output.
string run_script(const string& script) {
    istringstream in(script);
    ostringstream out;
    delivery::Console console(in, out);
    console.run();
    return out.str();
}

}  // namespace

// the menu loads the demo city and finishes every delivery.
TEST_CASE("the menu loads the demo city and finishes every delivery") {
    const string map_path = string(DELIVERY_GENERATED_DIR) + "/cli_demo_map.txt";
    const string orders_path = string(DELIVERY_GENERATED_DIR) + "/cli_demo_orders.txt";
    {
        ofstream map(map_path);
        map << delivery::kDemoMap;
        ofstream orders(orders_path);
        orders << delivery::kDemoOrders;
    }
    const string log_path = string(DELIVERY_GENERATED_DIR) + "/cli_log.csv";
    const string script = string("2\nabc\n1\n") + map_path + "\n0\n2\n10\n4\n" +
                               orders_path +
                               "\n9\n5\n8\n7\n10\n4\n11\n12\n" + log_path + "\n0\n";
    const string out = run_script(script);

    CHECK(out.find("Load a map first.") != string::npos);
    CHECK(out.find("Unknown command.") != string::npos);
    CHECK(out.find("Loaded 10 corners. Depot 0 (Depot).") != string::npos);
    CHECK(out.find("Loaded 5 orders.") != string::npos);
    CHECK(out.find("1  Ada -> Bob  weight 2  priority 0  dest 3  Pending") != string::npos);
    CHECK(out.find("Dispatched. Waiting express 0, normal 1.") != string::npos);
    CHECK(out.find("Truck 1") != string::npos);
    CHECK(out.find("driving") != string::npos);
    CHECK(out.find("Delivered 5, in transit 0, pending 0.") != string::npos);
    CHECK(out.find("4  Gina -> Hank  weight 1  priority 5  dest 4  Delivered  created 0  in transit 0") !=
          string::npos);
    CHECK(out.find("Accepted") != string::npos);
    CHECK(out.find("Goodbye.") != string::npos);

    ifstream log(log_path);
    REQUIRE(log);
    stringstream buffer;
    buffer << log.rdbuf();
    const string saved = buffer.str();
    CHECK(saved.find("time,tracking_id,event,note") != string::npos);
    CHECK(saved.find("4,Accepted,express") != string::npos);
    CHECK(saved.find(",Delivered,delivered") != string::npos);
}

// the menu can write a generated city without loading it.
TEST_CASE("the menu can write a generated city without loading it") {
    const string map_path = string(DELIVERY_GENERATED_DIR) + "/cli_gen_map.txt";
    const string orders_path = string(DELIVERY_GENERATED_DIR) + "/cli_gen_orders.txt";
    const string script = string("13\n7\n50\n4\n") + map_path + "\n" + orders_path + "\n0\n0\n";
    const string out = run_script(script);
    CHECK(out.find("Wrote 50 nodes,") != string::npos);
    CHECK(out.find("4 orders.") != string::npos);
    CHECK(out.find("Goodbye.") != string::npos);

    const delivery::CityGraph city = delivery::CityGraph::from_file(map_path);
    CHECK(city.node_count() == 50);
    CHECK(city.node(0).name == "Depot");
    const vector<vector<int>> zones = city.dfs_zones();
    REQUIRE(zones.size() == 1);
    CHECK(zones[0].size() == 50);

    ifstream orders(orders_path);
    REQUIRE(orders);
    int lines = 0;
    string line;
    while (getline(orders, line)) {
        if (!line.empty()) {
            ++lines;
        }
    }
    CHECK(lines == 4);
}
