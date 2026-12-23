#include "console.hpp"

#include "generator.hpp"

#include <cctype>
#include <cstdint>
#include <fstream>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>


using namespace std;
namespace delivery {
namespace {

// cut spaces off both ends.
void trim(string& text) {
    size_t begin = 0;
    while (begin < text.size() &&
           isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    size_t end = text.size();
    while (end > begin && isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    text = text.substr(begin, end - begin);
}

// true if the text is only digits, with an optional sign.
bool digits_only(const string& text, bool allow_sign) {
    if (text.empty()) {
        return false;
    }
    size_t index = 0;
    if (allow_sign && (text[0] == '+' || text[0] == '-')) {
        index = 1;
        if (text.size() == 1) {
            return false;
        }
    }
    for (size_t i = index; i < text.size(); ++i) {
        if (isdigit(static_cast<unsigned char>(text[i])) == 0) {
            return false;
        }
    }
    return true;
}

// short name for one log event.
const char* log_kind_name(LogKind kind) {
    switch (kind) {
    case LogKind::Accepted:
        return "Accepted";
    case LogKind::Selected:
        return "Selected";
    case LogKind::InTransit:
        return "InTransit";
    case LogKind::Delivered:
        return "Delivered";
    case LogKind::Delayed:
        return "Delayed";
    case LogKind::Rerouted:
        return "Rerouted";
    }
    return "Unknown";
}

// quote a csv field if it contains a comma or a quote.
string csv_field(const string& text) {
    const bool special = text.find_first_of(",\"\n\r") != string::npos;
    if (!special) {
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
    quoted += '"';
    return quoted;
}

// format a number with a fixed number of decimals.
string fixed_digits(double value, int digits) {
    if (value < 0) {
        value = 0;
    }
    double scale = 1;
    for (int i = 0; i < digits; ++i) {
        scale *= 10;
    }
    const auto scaled = static_cast<long long>(value * scale + 0.5);
    const auto div = static_cast<long long>(scale);
    string text = to_string(scaled / div);
    text.push_back('.');
    string tail = to_string(scaled % div);
    while (static_cast<int>(tail.size()) < digits) {
        tail.insert(tail.begin(), '0');
    }
    text += tail;
    return text;
}

// print a list of ids separated by spaces.
void write_ids(ostream& out, const vector<int>& ids) {
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i != 0) {
            out << ' ';
        }
        out << ids[i];
    }
}

}  // namespace

// remember the streams. no map is loaded yet.
Console::Console(istream& in, ostream& out) : in_(in), out_(out) {}

// menu loop until quit or end of input.
void Console::run() {
    out_ << "City delivery. Choose a number. Each answer goes on its own line.\n";
    while (!eof_) {
        print_menu();
        string choice;
        if (read_line("> ", choice) != Read::Ok) {
            break;
        }
        try {
            if (choice == "0") {
                out_ << "Goodbye.\n";
                return;
            }
            if (choice == "1") {
                load_map();
            } else if (choice == "2") {
                add_truck();
            } else if (choice == "3") {
                add_order();
            } else if (choice == "4") {
                load_orders();
            } else if (choice == "5") {
                dispatch();
            } else if (choice == "6") {
                step_once();
            } else if (choice == "7") {
                run_until_idle();
            } else if (choice == "8") {
                show_trucks();
            } else if (choice == "9") {
                show_orders();
            } else if (choice == "10") {
                search_order();
            } else if (choice == "11") {
                show_log();
            } else if (choice == "12") {
                save_log();
            } else if (choice == "13") {
                generate();
            } else if (choice == "14") {
                choose_method();
            } else if (choice == "15") {
                set_road(false);
            } else if (choice == "16") {
                set_road(true);
            } else {
                out_ << "Unknown command.\n";
            }
        } catch (const exception& ex) {
            out_ << ex.what() << '\n';
        }
    }
}

// show the choices and the current clock.
void Console::print_menu() {
    if (sim_) {
        out_ << "Time " << sim_->time() << ". Trucks " << sim_->truck_count() << ". Orders "
             << sim_->orders().order_count() << ".\n";
    } else {
        out_ << "No map loaded.\n";
    }
    out_ << "1  Load map\n"
         << "2  Add truck\n"
         << "3  Add order\n"
         << "4  Load orders\n"
         << "5  Dispatch\n"
         << "6  Step once\n"
         << "7  Run until idle\n"
         << "8  Show trucks\n"
         << "9  Show orders\n"
         << "10 Search by tracking id\n"
         << "11 Show log\n"
         << "12 Save log\n"
         << "13 Generate city\n"
         << "14 Route method\n"
         << "15 Close road\n"
         << "16 Open road\n"
         << "0  Quit\n";
}

// prompt, then read one full line.
Console::Read Console::read_line(const char* prompt, string& line) {
    out_ << prompt << flush;
    if (!getline(in_, line)) {
        eof_ = true;
        return Read::End;
    }
    trim(line);
    return Read::Ok;
}

// keep asking until the line is an integer, or input ends.
Console::Read Console::read_int(const char* prompt, int& value) {
    string line;
    const Read read = read_line(prompt, line);
    if (read != Read::Ok) {
        return read;
    }
    if (!digits_only(line, true)) {
        out_ << "Enter a whole number.\n";
        return Read::Bad;
    }
    try {
        const long parsed = stol(line);
        if (parsed < numeric_limits<int>::min() || parsed > numeric_limits<int>::max()) {
            out_ << "Enter a whole number.\n";
            return Read::Bad;
        }
        value = static_cast<int>(parsed);
        return Read::Ok;
    } catch (const exception&) {
        out_ << "Enter a whole number.\n";
        return Read::Bad;
    }
}

// same, for an unsigned seed.
Console::Read Console::read_u32(const char* prompt, uint32_t& value) {
    string line;
    const Read read = read_line(prompt, line);
    if (read != Read::Ok) {
        return read;
    }
    if (!digits_only(line, false)) {
        out_ << "Enter a whole number from 0 to 4294967295.\n";
        return Read::Bad;
    }
    try {
        const unsigned long parsed = stoul(line);
        if (parsed > 4294967295UL) {
            out_ << "Enter a whole number from 0 to 4294967295.\n";
            return Read::Bad;
        }
        value = static_cast<uint32_t>(parsed);
        return Read::Ok;
    } catch (const exception&) {
        out_ << "Enter a whole number from 0 to 4294967295.\n";
        return Read::Bad;
    }
}

// complain if the user tries an action before loading a map.
bool Console::ready() {
    if (!sim_) {
        out_ << "Load a map first.\n";
        return false;
    }
    return true;
}

// count how many orders are pending, in transit, delivered, and delayed.
void Console::count_states(int& pending, int& transit, int& delivered, int& delayed) const {
    pending = 0;
    transit = 0;
    delivered = 0;
    delayed = 0;
    const int count = sim_->orders().order_count();
    for (int id = 1; id <= count; ++id) {
        const Order* order = sim_->orders().find(id);
        if (order == nullptr) {
            continue;
        }
        if (order->state == PackageState::Pending) {
            ++pending;
        } else if (order->state == PackageState::InTransit) {
            ++transit;
        } else if (order->state == PackageState::Delivered) {
            ++delivered;
        } else if (order->state == PackageState::Delayed) {
            ++delayed;
        }
    }
}

// one order line for the console.
void Console::print_order(const Order& order, bool with_times) {
    out_ << order.tracking_id << "  " << order.sender << " -> " << order.recipient << "  weight "
         << order.weight << "  priority " << order.priority << "  dest " << order.destination
         << "  " << state_name(order.state);
    if (with_times) {
        out_ << "  created " << order.created_at << "  in transit ";
        if (order.in_transit_at == kTimeUnset) {
            out_ << "-";
        } else {
            out_ << order.in_transit_at;
        }
        out_ << "  delivered ";
        if (order.delivered_at == kTimeUnset) {
            out_ << "-";
        } else {
            out_ << order.delivered_at;
        }
    }
    out_ << '\n';
}

// load the map file and create the simulation.
void Console::load_map() {
    string path;
    if (read_line("Map file:\n", path) != Read::Ok) {
        return;
    }
    int depot = 0;
    if (read_int("Depot id:\n", depot) != Read::Ok) {
        return;
    }
    auto next = make_unique<Simulation>(CityGraph::from_file(path), depot);
    const int corners = next->city().node_count();
    const string name = next->city().node(depot).name;
    sim_ = move(next);
    out_ << "Loaded " << corners << " corners. Depot " << depot << " (" << name << ").\n";
}

// read a capacity and add the truck.
void Console::add_truck() {
    if (!ready()) {
        return;
    }
    int capacity = 0;
    if (read_int("Capacity:\n", capacity) != Read::Ok) {
        return;
    }
    sim_->add_truck(capacity);
    out_ << "Truck " << sim_->truck_count() << " capacity " << capacity << ".\n";
}

// read the order fields and accept them.
void Console::add_order() {
    if (!ready()) {
        return;
    }
    string sender;
    string recipient;
    if (read_line("Sender:\n", sender) != Read::Ok) {
        return;
    }
    if (read_line("Recipient:\n", recipient) != Read::Ok) {
        return;
    }
    int weight = 0;
    int priority = 0;
    int destination = 0;
    if (read_int("Weight:\n", weight) != Read::Ok) {
        return;
    }
    if (read_int("Priority:\n", priority) != Read::Ok) {
        return;
    }
    if (read_int("Destination:\n", destination) != Read::Ok) {
        return;
    }
    const int id = sim_->accept_order(sender, recipient, weight, priority, destination);
    out_ << "Accepted order " << id << ".\n";
}

// read a path and load that order file.
void Console::load_orders() {
    if (!ready()) {
        return;
    }
    string path;
    if (read_line("Orders file:\n", path) != Read::Ok) {
        return;
    }
    const int before = sim_->orders().order_count();
    sim_->load_orders_file(path);
    out_ << "Loaded " << (sim_->orders().order_count() - before) << " orders.\n";
}

// dispatch, then show how the two route methods compared.
void Console::dispatch() {
    if (!ready()) {
        return;
    }
    sim_->dispatch();
    out_ << "Dispatched. Waiting express " << sim_->orders().express_waiting() << ", normal "
         << sim_->orders().normal_waiting() << ".\n";
    print_comparison();
}

// one simulation minute.
void Console::step_once() {
    if (!ready()) {
        return;
    }
    sim_->step();
    out_ << "Time is " << sim_->time() << ".\n";
}

// menu loop until quit or end of input.
void Console::run_until_idle() {
    if (!ready()) {
        return;
    }
    int steps = 0;
    while (true) {
        bool moving = false;
        bool blocked = false;
        for (const TruckReport& report : sim_->reports()) {
            if (report.waiting) {
                blocked = true;
            }
            if (report.on_road && !report.waiting) {
                moving = true;
            }
        }
        if (moving) {
            sim_->step();
            ++steps;
            continue;
        }
        if (!sim_->orders().has_waiting()) {
            if (blocked) {
                out_ << "A truck is waiting for a road to reopen.\n";
            }
            break;
        }
        const int before = sim_->orders().express_waiting() + sim_->orders().normal_waiting();
        sim_->dispatch();
        bool driving = false;
        bool still_blocked = blocked;
        for (const TruckReport& report : sim_->reports()) {
            if (report.waiting) {
                still_blocked = true;
            }
            if (report.on_road && !report.waiting) {
                driving = true;
            }
        }
        const int after = sim_->orders().express_waiting() + sim_->orders().normal_waiting();
        if (after == before && !driving) {
            if (still_blocked) {
                out_ << "A truck is waiting for a road to reopen.\n";
            } else {
                out_ << "Stopped. " << after << " orders are still waiting.\n";
            }
            break;
        }
    }
    int pending = 0;
    int transit = 0;
    int delivered = 0;
    int delayed = 0;
    count_states(pending, transit, delivered, delayed);
    out_ << "Ran " << steps << " steps. Time is " << sim_->time() << ". Delivered " << delivered
         << ", in transit " << transit << ", pending " << pending;
    if (delayed > 0) {
        out_ << ", delayed " << delayed;
    }
    out_ << ".\n";
}

// dump truck reports.
void Console::show_trucks() {
    if (!ready()) {
        return;
    }
    if (sim_->truck_count() == 0) {
        out_ << "No trucks.\n";
        return;
    }
    for (const TruckReport& report : sim_->reports()) {
        const char* motion = "idle";
        if (report.waiting) {
            motion = "waiting";
        } else if (report.on_road) {
            motion = "driving";
        }
        out_ << "Truck " << report.id << "  capacity " << report.capacity << "  location "
             << report.location << "  " << motion << "  load "
             << report.load_weight << "  cost " << report.cost << "\n  stops: ";
        write_ids(out_, report.stops);
        out_ << "\n  stack: ";
        write_ids(out_, report.packages_top_to_bottom);
        out_ << '\n';
    }
}

// dump every order.
void Console::show_orders() {
    if (!ready()) {
        return;
    }
    const int count = sim_->orders().order_count();
    if (count == 0) {
        out_ << "No orders.\n";
        return;
    }
    for (int id = 1; id <= count; ++id) {
        const Order* order = sim_->orders().find(id);
        if (order != nullptr) {
            print_order(*order, false);
        }
    }
}

// find and print one order.
void Console::search_order() {
    if (!ready()) {
        return;
    }
    int id = 0;
    if (read_int("Tracking id:\n", id) != Read::Ok) {
        return;
    }
    const Order* order = sim_->orders().find(id);
    if (order == nullptr) {
        out_ << "No order with that tracking id.\n";
        return;
    }
    print_order(*order, true);
}

// print the linked-list log.
void Console::show_log() {
    if (!ready()) {
        return;
    }
    if (sim_->orders().log().empty()) {
        out_ << "Log is empty.\n";
        return;
    }
    for (const LogEntry& entry : sim_->orders().log()) {
        out_ << entry.time << "  " << entry.tracking_id << "  " << log_kind_name(entry.kind) << "  "
             << entry.note << '\n';
    }
}

// save that log as csv.
void Console::save_log() {
    if (!ready()) {
        return;
    }
    string path;
    if (read_line("Log file:\n", path) != Read::Ok) {
        return;
    }
    ofstream file(path);
    if (!file) {
        throw runtime_error("Cannot write file: " + path);
    }
    file << "time,tracking_id,event,note\n";
    int lines = 0;
    for (const LogEntry& entry : sim_->orders().log()) {
        file << entry.time << ',' << entry.tracking_id << ',' << log_kind_name(entry.kind) << ','
             << csv_field(entry.note) << '\n';
        ++lines;
    }
    if (!file) {
        throw runtime_error("Cannot write file: " + path);
    }
    out_ << "Saved " << lines << " log lines to " << path << ".\n";
}

// generate a city and write the two files.
void Console::generate() {
    uint32_t seed = 0;
    int nodes = 0;
    int orders = 0;
    int capacity = 0;
    string map_path;
    string orders_path;
    if (read_u32("Seed:\n", seed) != Read::Ok) {
        return;
    }
    if (read_int("Nodes (50 to 10000):\n", nodes) != Read::Ok) {
        return;
    }
    if (read_int("Orders (0 to 100000):\n", orders) != Read::Ok) {
        return;
    }
    if (read_line("Map file:\n", map_path) != Read::Ok) {
        return;
    }
    if (read_line("Orders file:\n", orders_path) != Read::Ok) {
        return;
    }
    if (read_int("Truck capacity, or 0 to only write the files:\n", capacity) != Read::Ok) {
        return;
    }
    const GeneratedCity city = generate_city(seed, nodes, orders);
    write_generated_city(city, map_path, orders_path);
    out_ << "Wrote " << city.nodes << " nodes, " << city.roads << " roads, " << city.orders
         << " orders.\n";
    if (capacity == 0) {
        return;
    }
    auto next = make_unique<Simulation>(CityGraph::from_text(city.map_text), 0);
    next->add_truck(capacity);
    next->load_orders_text(city.orders_text);
    sim_ = move(next);
    out_ << "Loaded the generated city. Depot 0 (Depot). Truck capacity " << capacity << ".\n";
}

// ask which route method to use.
void Console::choose_method() {
    if (!ready()) {
        return;
    }
    int choice = 0;
    if (read_int("1 nearest neighbour, 2 two-opt:\n", choice) != Read::Ok) {
        return;
    }
    if (choice == 1) {
        sim_->set_route_method(RouteMethod::NearestNeighbour);
        out_ << "Route method is nearest neighbour.\n";
    } else if (choice == 2) {
        sim_->set_route_method(RouteMethod::TwoOpt);
        out_ << "Route method is 2-opt.\n";
    } else {
        out_ << "Enter 1 or 2.\n";
    }
}

// ask for two corners and open or close that road.
void Console::set_road(bool open) {
    if (!ready()) {
        return;
    }
    int from = 0;
    int to = 0;
    if (read_int("From node:\n", from) != Read::Ok) {
        return;
    }
    if (read_int("To node:\n", to) != Read::Ok) {
        return;
    }
    sim_->set_road_open(from, to, open);
    out_ << (open ? "Opened" : "Closed") << " the road from " << sim_->city().node(from).name
         << " to " << sim_->city().node(to).name << ".\n";
}

// show cost and time for both route methods.
void Console::print_comparison() {
    const RouteComparison& both = sim_->comparison();
    if (!both.ready) {
        return;
    }
    out_ << "Nearest " << both.nearest.cost << " (" << fixed_digits(both.nearest.milliseconds, 3)
         << " ms). 2-opt " << both.two_opt.cost << " (" << fixed_digits(both.two_opt.milliseconds, 3)
         << " ms). ";
    if (both.nearest.cost > 0) {
        const double saved =
            static_cast<double>(both.nearest.cost - both.two_opt.cost) * 100.0 /
            static_cast<double>(both.nearest.cost);
        out_ << "Saved " << fixed_digits(saved, 1) << "%.\n";
    } else {
        out_ << "Saved 0%.\n";
    }
}

}  // namespace delivery
