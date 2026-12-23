#include "city_graph.hpp"
#include "generator.hpp"
#include "simulation.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>


using namespace std;
namespace {

struct Row {
    string section;
    string size;
    string metric;
    string value;
    string unit;
    string detail;
};

// format a timing number for the report.
string digits(double value, int places) {
    const bool negative = value < 0;
    if (negative) {
        value = -value;
    }
    double scale = 1;
    for (int i = 0; i < places; ++i) {
        scale *= 10;
    }
    const auto scaled = static_cast<long long>(value * scale + 0.5);
    const auto div = static_cast<long long>(scale);
    string text = to_string(scaled / div);
    if (negative) {
        text.insert(text.begin(), '-');
    }
    text.push_back('.');
    string tail = to_string(scaled % div);
    while (static_cast<int>(tail.size()) < places) {
        tail.insert(tail.begin(), '0');
    }
    text += tail;
    return text;
}

// run a function and return how many milliseconds it took.
template <typename F>
double millis_of(F&& fn) {
    const auto start = chrono::steady_clock::now();
    fn();
    const auto stop = chrono::steady_clock::now();
    return chrono::duration<double, milli>(stop - start).count();
}

// build the tracking ids the lookup bench will ask for.
vector<int> query_ids(int count) {
    const int queries = count <= 1000 ? count : 1000;
    vector<int> ids;
    ids.reserve(static_cast<size_t>(queries));
    for (int i = 0; i < queries; ++i) {
        const int id = 1 + static_cast<int>((static_cast<long long>(i) * count) / queries);
        ids.push_back(id > count ? count : id);
    }
    return ids;
}

// time avl lookups as the order count grows.
void time_lookups(vector<Row>& rows, int count) {
    const string map = "2 1\n0 0 0 Depot\n1 10 0 Shop\n0 1 1\n";
    delivery::Simulation sim(delivery::CityGraph::from_text(map), 0);
    sim.add_truck(10);
    for (int i = 0; i < count; ++i) {
        sim.accept_order("Ada", "Bob", 1, 0, 1);
    }

    vector<delivery::Order> linear;
    linear.reserve(static_cast<size_t>(count));
    for (int id = 1; id <= count; ++id) {
        linear.push_back(*sim.orders().find(id));
    }
    const vector<int> queries = query_ids(count);

    auto avl_pass = [&]() {
        long long sink = 0;
        for (const int id : queries) {
            const delivery::Order* order = sim.orders().find(id);
            sink += order == nullptr ? 0 : order->weight;
        }
        return sink;
    };
    auto linear_pass = [&]() {
        long long sink = 0;
        for (const int id : queries) {
            for (const delivery::Order& order : linear) {
                if (order.tracking_id == id) {
                    sink += order.weight;
                    break;
                }
            }
        }
        return sink;
    };

    volatile long long keep = 0;
    double avl_ms = 1.0e300;
    double linear_ms = 1.0e300;
    for (int pass = 0; pass < 3; ++pass) {
        long long avl_sink = 0;
        const double avl = millis_of([&]() { avl_sink = avl_pass(); });
        long long linear_sink = 0;
        const double linear = millis_of([&]() { linear_sink = linear_pass(); });
        if (avl < avl_ms) {
            avl_ms = avl;
        }
        if (linear < linear_ms) {
            linear_ms = linear;
        }
        keep += avl_sink + linear_sink;
    }

    const string size = to_string(count);
    const string detail = to_string(queries.size()) +
                               " lookups, best of 3 passes. Sink " + to_string(keep);
    const double avl_each = avl_ms * 1000.0 / static_cast<double>(queries.size());
    const double linear_each = linear_ms * 1000.0 / static_cast<double>(queries.size());
    rows.push_back(Row{"lookup", size, "avl_ms", digits(avl_ms, 3), "ms", detail});
    rows.push_back(Row{"lookup", size, "linear_ms", digits(linear_ms, 3), "ms", detail});
    rows.push_back(Row{"lookup", size, "avl_us_each", digits(avl_each, 3), "us", detail});
    rows.push_back(Row{"lookup", size, "linear_us_each", digits(linear_each, 3), "us", detail});
    if (keep == 0) {
        cerr << "Lookup sink was zero for " << count << " packages.\n";
    }
}

// time bfs, dfs zones, and dijkstra on a generated city.
void time_graph(vector<Row>& rows) {
    const delivery::GeneratedCity city = delivery::generate_city(1, 5000, 0);
    delivery::CityGraph graph = delivery::CityGraph::from_text(city.map_text);
    double search_ms = 0;
    for (int pass = 0; pass < 5; ++pass) {
        search_ms += millis_of([&]() { graph.dijkstra_from(0); });
    }
    search_ms /= 5.0;
    rows.push_back(Row{"dijkstra", "5000", "full_search_ms", digits(search_ms, 3), "ms",
                       to_string(graph.node_count()) + " nodes, " +
                           to_string(graph.road_count()) + " roads, mean of 5"});

    const delivery::GeneratedCity jobs = delivery::generate_city(3, 2000, 80);
    delivery::Simulation sim(delivery::CityGraph::from_text(jobs.map_text), 0);
    sim.add_truck(100000);
    sim.load_orders_text(jobs.orders_text);
    const double dispatch_ms = millis_of([&]() { sim.dispatch(); });
    rows.push_back(Row{"dispatch", "2000", "dispatch_ms", digits(dispatch_ms, 3), "ms",
                       "80 orders, 1 truck, " + to_string(sim.city().road_count()) + " roads"});

    sim.step();
    int from = 0;
    int to = -1;
    for (const delivery::Road& road : sim.city().roads_from(0)) {
        to = road.to;
        break;
    }
    if (to < 0) {
        throw runtime_error("Generated city has no road out of the depot");
    }
    const double reroute_ms = millis_of([&]() { sim.set_road_open(from, to, false); });
    rows.push_back(Row{"reroute", "2000", "closure_ms", digits(reroute_ms, 3), "ms",
                       "close road " + to_string(from) + "-" + to_string(to)});
}

// time nearest neighbour against 2-opt.
int time_routes(vector<Row>& rows) {
    const int seeds = 20;
    int worse = 0;
    const int counts[] = {5, 10, 20, 50};
    for (const int stops : counts) {
        double nearest_sum = 0;
        double two_sum = 0;
        double nearest_ms = 0;
        double two_ms = 0;
        for (int seed = 1; seed <= seeds; ++seed) {
            const delivery::GeneratedCity city = delivery::generate_city(static_cast<uint32_t>(seed), 80, 0);
            delivery::Simulation sim(delivery::CityGraph::from_text(city.map_text), 0);
            sim.add_truck(100);
            for (int dest = 1; dest <= stops; ++dest) {
                sim.accept_order("Ada", "Bob", 1, 0, dest);
            }
            sim.dispatch();
            const delivery::RouteComparison& both = sim.comparison();
            if (!both.ready || static_cast<int>(both.nearest.stops.size()) != stops + 2 ||
                static_cast<int>(both.two_opt.stops.size()) != stops + 2) {
                ++worse;
                continue;
            }
            if (both.two_opt.cost > both.nearest.cost) {
                ++worse;
            }
            nearest_sum += static_cast<double>(both.nearest.cost);
            two_sum += static_cast<double>(both.two_opt.cost);
            nearest_ms += both.nearest.milliseconds;
            two_ms += both.two_opt.milliseconds;
        }
        const double n = static_cast<double>(seeds);
        const double saved = nearest_sum > 0 ? (nearest_sum - two_sum) * 100.0 / nearest_sum : 0;
        const string size = to_string(stops);
        const string detail = to_string(seeds) + " seeds, 80 nodes, one order per stop";
        rows.push_back(Row{"route", size, "nearest_mean", digits(nearest_sum / n, 1), "minutes", detail});
        rows.push_back(Row{"route", size, "two_opt_mean", digits(two_sum / n, 1), "minutes", detail});
        rows.push_back(Row{"route", size, "saved_percent", digits(saved, 2), "percent", detail});
        rows.push_back(
            Row{"route", size, "nearest_order_us", digits(nearest_ms / n * 1000.0, 3), "us", detail});
        rows.push_back(
            Row{"route", size, "two_opt_order_us", digits(two_ms / n * 1000.0, 3), "us", detail});
        rows.push_back(Row{"route", size, "extra_order_us",
                           digits((two_ms - nearest_ms) / n * 1000.0, 3), "us", detail});
    }
    return worse;
}

// quote a csv field when it needs it.
string csv_field(const string& text) {
    if (text.find_first_of(",\"\n") == string::npos) {
        return text;
    }
    string quoted = "\"";
    for (char ch : text) {
        if (ch == '"') {
            quoted += "\"\"";
        } else {
            quoted += ch;
        }
    }
    quoted.push_back('"');
    return quoted;
}

}  // namespace

// run the benches and write the csv and markdown reports.
int main(int argc, char** argv) {
    const string csv_path = argc > 1 ? argv[1] : "bench/results.csv";
    const string md_path = argc > 2 ? argv[2] : "bench/results.md";
    try {
        vector<Row> rows;
        time_lookups(rows, 1000);
        time_lookups(rows, 10000);
        time_lookups(rows, 100000);
        time_graph(rows);
        const int worse = time_routes(rows);

        ofstream csv(csv_path);
        ofstream md(md_path);
        if (!csv || !md) {
            cerr << "Cannot write benchmark results.\n";
            return 1;
        }
        csv << "section,size,metric,value,unit,detail\n";
        md << "# Benchmark results\n\n";
        md << "Release build. Lookup times are the best of three passes. ";
        md << "Route rows are means over 20 seeds.\n\n";
        md << "| Section | Size | Metric | Value | Unit |\n";
        md << "| --- | --- | --- | --- | --- |\n";
        for (const Row& row : rows) {
            csv << csv_field(row.section) << ',' << csv_field(row.size) << ',' << csv_field(row.metric)
                << ',' << csv_field(row.value) << ',' << csv_field(row.unit) << ','
                << csv_field(row.detail) << '\n';
            md << "| " << row.section << " | " << row.size << " | " << row.metric << " | " << row.value
               << " | " << row.unit << " |\n";
            cout << row.section << " " << row.size << " " << row.metric << " " << row.value << " "
                      << row.unit << '\n';
        }
        if (worse != 0) {
            cerr << "2-opt was longer than nearest neighbour, or a tour was incomplete, "
                      << worse << " time(s).\n";
            return 1;
        }
    } catch (const exception& ex) {
        cerr << ex.what() << '\n';
        return 1;
    }
    return 0;
}
