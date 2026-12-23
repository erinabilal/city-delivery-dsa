#include "simulation.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>


using namespace std;
namespace delivery {
namespace {

struct DestinationGroup {
    int node = 0;
    vector<int> ids;
};

// add up depot -> stops -> depot for one visit order.
long long tour_cost(const vector<vector<long long>>& dist, const vector<int>& matrix_index) {
    if (matrix_index.empty()) {
        return 0;
    }
    long long cost = dist[0][static_cast<size_t>(matrix_index.front())];
    for (size_t i = 1; i < matrix_index.size(); ++i) {
        cost += dist[static_cast<size_t>(matrix_index[i - 1])]
                    [static_cast<size_t>(matrix_index[i])];
    }
    cost += dist[static_cast<size_t>(matrix_index.back())][0];
    return cost;
}

// nearest neighbour: always go to the closest unused stop.
vector<int> nearest_visit(const vector<DestinationGroup>& groups,
                               const vector<vector<long long>>& dist) {
    vector<char> used(groups.size(), 0);
    vector<int> visit;
    int current = 0;
    for (size_t placed = 0; placed < groups.size(); ++placed) {
        int best = -1;
        long long best_distance = 0;
        for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
            if (used[static_cast<size_t>(i)] != 0) {
                continue;
            }
            const long long distance = dist[static_cast<size_t>(current)][static_cast<size_t>(i + 1)];
            const bool closer = best < 0 || distance < best_distance;
            const bool tie = best >= 0 && distance == best_distance &&
                             groups[static_cast<size_t>(i)].node <
                                 groups[static_cast<size_t>(best)].node;
            if (closer || tie) {
                best = i;
                best_distance = distance;
            }
        }
        used[static_cast<size_t>(best)] = 1;
        visit.push_back(best);
        current = best + 1;
    }
    return visit;
}

// 2-opt: reverse a slice whenever that shortens the trip.
vector<int> two_opt_visit(const vector<vector<long long>>& dist, vector<int> visit) {
    const int count = static_cast<int>(visit.size());
    if (count < 2) {
        return visit;
    }
    vector<int> seq(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        seq[static_cast<size_t>(i)] = visit[static_cast<size_t>(i)] + 1;
    }
    bool improved = true;
    while (improved) {
        improved = false;
        for (int i = 0; i < count; ++i) {
            for (int k = i + 1; k < count; ++k) {
                const int prev = i == 0 ? 0 : seq[static_cast<size_t>(i - 1)];
                const int next = k + 1 == count ? 0 : seq[static_cast<size_t>(k + 1)];
                const long long before = dist[static_cast<size_t>(prev)][static_cast<size_t>(seq[static_cast<size_t>(i)])] +
                                         dist[static_cast<size_t>(seq[static_cast<size_t>(k)])][static_cast<size_t>(next)];
                const long long after = dist[static_cast<size_t>(prev)][static_cast<size_t>(seq[static_cast<size_t>(k)])] +
                                        dist[static_cast<size_t>(seq[static_cast<size_t>(i)])][static_cast<size_t>(next)];
                if (after < before) {
                    reverse(seq.begin() + i, seq.begin() + k + 1);
                    improved = true;
                }
            }
        }
    }
    for (int i = 0; i < count; ++i) {
        visit[static_cast<size_t>(i)] = seq[static_cast<size_t>(i)] - 1;
    }
    return visit;
}

// cut spaces off both ends.
void trim_copy(string& text) {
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

// true if the line has nothing but spaces.
bool blank_line(const string& text) {
    for (char ch : text) {
        if (isspace(static_cast<unsigned char>(ch)) == 0) {
            return false;
        }
    }
    return true;
}

// read a whole integer, allowing a leading sign.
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
        if (isdigit(static_cast<unsigned char>(text[i])) == 0) {
            return false;
        }
    }
    try {
        const long parsed = stol(text);
        if (parsed < numeric_limits<int>::min() || parsed > numeric_limits<int>::max()) {
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    } catch (const exception&) {
        return false;
    }
}

}  // namespace

// store the city, open the book, and size the path cache.
Simulation::Simulation(CityGraph city, int depot_id)
    : city_(move(city)),
      book_(city_, depot_id),
      cache_(static_cast<size_t>(city_.node_count())) {}

// add an empty truck parked at the depot.
void Simulation::add_truck(int capacity) {
    if (capacity <= 0) {
        throw runtime_error("Truck capacity must be positive");
    }
    Truck truck;
    truck.id = static_cast<int>(trucks_.size()) + 1;
    truck.capacity = capacity;
    truck.location = book_.depot_id();
    trucks_.push_back(move(truck));
}

// refuse an overweight package, then accept the order.
int Simulation::accept_order(const string& sender, const string& recipient, int weight,
                             int priority, int destination) {
    int max_capacity = 0;
    for (const Truck& truck : trucks_) {
        if (truck.capacity > max_capacity) {
            max_capacity = truck.capacity;
        }
    }
    if (weight > max_capacity) {
        throw runtime_error("No truck can carry this weight");
    }
    return book_.accept(sender, recipient, weight, priority, destination);
}

// refuse the batch if any package is too heavy, then load it.
void Simulation::load_orders_text(const string& text) {
    int max_capacity = 0;
    for (const Truck& truck : trucks_) {
        if (truck.capacity > max_capacity) {
            max_capacity = truck.capacity;
        }
    }

    istringstream in(text);
    string line;
    int line_number = 0;
    while (getline(in, line)) {
        ++line_number;
        trim_copy(line);
        if (blank_line(line)) {
            continue;
        }
        vector<string> parts;
        string part;
        istringstream row(line);
        while (getline(row, part, ',')) {
            trim_copy(part);
            parts.push_back(move(part));
        }
        int weight = 0;
        if (parts.size() == 5 && parse_i32(parts[2], weight) && weight > max_capacity) {
            throw runtime_error("Order line " + to_string(line_number) +
                                     ": No truck can carry this weight");
        }
    }
    book_.load_text(text);
}

// read the order file and load its text.
void Simulation::load_orders_file(const string& path) {
    ifstream in(path);
    if (!in) {
        throw runtime_error("Cannot open order file: " + path);
    }
    ostringstream buffer;
    buffer << in.rdbuf();
    load_orders_text(buffer.str());
}

// run dijkstra once per source and reuse it.
const Simulation::CacheEntry& Simulation::routes_from(int source) {
    if (cache_.size() != static_cast<size_t>(city_.node_count())) {
        cache_.assign(static_cast<size_t>(city_.node_count()), CacheEntry{});
    }
    CacheEntry& entry = cache_[static_cast<size_t>(source)];
    if (!entry.ready) {
        // one full search per source, reused for every later target from there.
        const ShortestMap map = city_.dijkstra_from(source);
        entry.distance = map.distance;
        entry.parent = map.parent;
        entry.ready = true;
    }
    return entry;
}

// cached distance, or an error if the corners aren't joined.
long long Simulation::distance_between(int from, int to) {
    const CacheEntry& map = routes_from(from);
    const long long distance = map.distance[static_cast<size_t>(to)];
    if (distance == numeric_limits<long long>::max()) {
        throw runtime_error("No route from " + to_string(from) + " to " +
                                 to_string(to));
    }
    return distance;
}

// rebuild the cached path from parent pointers.
vector<int> Simulation::path_between(int from, int to) {
    if (from == to) {
        return {from};
    }
    const CacheEntry& map = routes_from(from);
    if (map.distance[static_cast<size_t>(to)] == numeric_limits<long long>::max()) {
        throw runtime_error("No route from " + to_string(from) + " to " +
                                 to_string(to));
    }
    vector<int> nodes;
    int guard = city_.node_count() + 1;
    for (int at = to; at != -1; at = map.parent[static_cast<size_t>(at)]) {
        nodes.push_back(at);
        if (at == from) {
            break;
        }
        if (--guard < 0) {
            throw logic_error("Shortest path parent chain is broken");
        }
    }
    if (nodes.empty() || nodes.back() != from) {
        throw logic_error("Shortest path did not reach the source");
    }
    reverse(nodes.begin(), nodes.end());
    return nodes;
}

// append a leg, skipping the corner we already stored.
void Simulation::extend_path(vector<int>& path, const vector<int>& leg) const {
    if (leg.empty()) {
        throw logic_error("Route leg is empty");
    }
    if (path.empty()) {
        path = leg;
        return;
    }
    if (path.back() != leg.front()) {
        throw logic_error("Route legs do not meet");
    }
    for (size_t i = 1; i < leg.size(); ++i) {
        path.push_back(leg[i]);
    }
}

// park the cargo, push the new id, then put the cargo back.
void Simulation::push_under(Stack<int>& packages, int id) const {
    // the stack only offers the top. park the current cargo, put the new
    // package at the bottom, then put the old cargo back so its top is unchanged.
    Stack<int> parked;
    while (!packages.empty()) {
        parked.push(packages.pop());
    }
    packages.push(id);
    while (!parked.empty()) {
        packages.push(parked.pop());
    }
}

// find stop number index in the linked list.
Simulation::PlannedStop& Simulation::stop_at(Truck& truck, int index) {
    int at = 0;
    for (PlannedStop& stop : truck.stops) {
        if (at == index) {
            return stop;
        }
        ++at;
    }
    throw logic_error("Stop index is out of range");
}

// same lookup on a const truck.
const Simulation::PlannedStop& Simulation::stop_at(const Truck& truck, int index) const {
    int at = 0;
    for (const PlannedStop& stop : truck.stops) {
        if (at == index) {
            return stop;
        }
        ++at;
    }
    throw logic_error("Stop index is out of range");
}

// build the stop order, the path, and the cargo stack for this truck.
void Simulation::plan_route(Truck& truck, const vector<int>& ids) {
    vector<DestinationGroup> groups;
    for (const int id : ids) {
        const Order* order = book_.find(id);
        if (order == nullptr) {
            throw logic_error("Selected order is missing");
        }
        int found = -1;
        for (int i = 0; i < static_cast<int>(groups.size()); ++i) {
            if (groups[static_cast<size_t>(i)].node == order->destination) {
                found = i;
                break;
            }
        }
        if (found < 0) {
            groups.push_back(DestinationGroup{order->destination, {}});
            found = static_cast<int>(groups.size()) - 1;
        }
        groups[static_cast<size_t>(found)].ids.push_back(id);
    }

    const int depot = book_.depot_id();
    vector<int> matrix_nodes;
    matrix_nodes.push_back(depot);
    for (const DestinationGroup& group : groups) {
        matrix_nodes.push_back(group.node);
    }
    const int matrix_count = static_cast<int>(matrix_nodes.size());
    vector<vector<long long>> dist(
        static_cast<size_t>(matrix_count),
        vector<long long>(static_cast<size_t>(matrix_count), 0));
    for (int row = 0; row < matrix_count; ++row) {
        for (int col = 0; col < matrix_count; ++col) {
            if (row == col) {
                continue;
            }
            dist[static_cast<size_t>(row)][static_cast<size_t>(col)] =
                distance_between(matrix_nodes[static_cast<size_t>(row)],
                                 matrix_nodes[static_cast<size_t>(col)]);
        }
    }

    const auto nearest_started = chrono::steady_clock::now();
    const vector<int> nearest = nearest_visit(groups, dist);
    const auto nearest_finished = chrono::steady_clock::now();
    const auto two_opt_started = chrono::steady_clock::now();
    const vector<int> improved = two_opt_visit(dist, nearest);
    const auto two_opt_finished = chrono::steady_clock::now();

    auto quote_for = [&](const vector<int>& visit_order, double milliseconds) {
        RouteQuote quote;
        quote.milliseconds = milliseconds;
        quote.stops.push_back(depot);
        vector<int> destinations;
        vector<int> matrix_index;
        for (const int index : visit_order) {
            const int node = groups[static_cast<size_t>(index)].node;
            destinations.push_back(node);
            matrix_index.push_back(index + 1);
            quote.stops.push_back(node);
        }
        if (!visit_order.empty()) {
            quote.stops.push_back(depot);
        }
        quote.cost = tour_cost(dist, matrix_index);
        quote.path = tour_path(destinations);
        return quote;
    };
    const double nearest_ms = chrono::duration<double, milli>(nearest_finished - nearest_started).count();
    const double two_opt_ms = chrono::duration<double, milli>(two_opt_finished - two_opt_started).count();
    comparison_.ready = true;
    comparison_.nearest = quote_for(nearest, nearest_ms);
    comparison_.two_opt = quote_for(improved, two_opt_ms);

    const vector<int> visit = method_ == RouteMethod::TwoOpt ? improved : nearest;

    vector<PlannedStop> stops;
    vector<int> path;
    long long cost = 0;
    stops.push_back(PlannedStop{depot, false, false});
    int current = depot;
    for (const int index : visit) {
        const int node = groups[static_cast<size_t>(index)].node;
        const vector<int> leg = path_between(current, node);
        extend_path(path, leg);
        cost += distance_between(current, node);
        stops.push_back(PlannedStop{node, true, false});
        current = node;
    }
    if (!visit.empty()) {
        const vector<int> home = path_between(current, depot);
        extend_path(path, home);
        cost += distance_between(current, depot);
        stops.push_back(PlannedStop{depot, false, false});
    }

    // paths are known, so a missing road can no longer leave the truck half-loaded.
    truck.stops.clear();
    truck.packages.clear();
    truck.leg.clear();
    truck.planned_path = move(path);
    truck.next_stop = 0;
    truck.leg_at = 0;
    truck.time_left = 0;
    truck.load_weight = 0;
    truck.cost = cost;
    truck.traveled = 0;
    truck.waiting = false;
    truck.hold_after_leg = false;
    truck.waiting_at_end = false;
    truck.left_depot = false;
    truck.location = depot;
    truck.on_road = !visit.empty();
    for (const PlannedStop& stop : stops) {
        truck.stops.push_back(stop);
    }

    // last stop's packages go on first (the bottom). within a stop, the first
    // selected package is pushed last so it sits on top of that group.
    for (int v = static_cast<int>(visit.size()) - 1; v >= 0; --v) {
        const DestinationGroup& group = groups[static_cast<size_t>(visit[static_cast<size_t>(v)])];
        for (int i = static_cast<int>(group.ids.size()) - 1; i >= 0; --i) {
            const int id = group.ids[static_cast<size_t>(i)];
            const Order* order = book_.find(id);
            truck.packages.push(id);
            truck.load_weight += order->weight;
            book_.mark_in_transit(id, time_);
        }
    }
}

// queue one extra depot pickup under the packages already loaded.
void Simulation::append_order(Truck& truck, int id) {
    const Order* order = book_.find(id);
    if (order == nullptr) {
        throw logic_error("Selected order is missing");
    }
    if (truck.stops.empty()) {
        throw logic_error("Truck has no route to extend");
    }
    const int depot = book_.depot_id();
    const PlannedStop last = stop_at(truck, static_cast<int>(truck.stops.size()) - 1);
    if (last.node != depot) {
        throw logic_error("Route does not end at the depot");
    }
    const int destination = order->destination;
    const vector<int> outbound = path_between(depot, destination);
    const vector<int> inbound = path_between(destination, depot);
    const long long extra = distance_between(depot, destination) + distance_between(destination, depot);

    stop_at(truck, static_cast<int>(truck.stops.size()) - 1).pickup = true;
    extend_path(truck.planned_path, outbound);
    extend_path(truck.planned_path, inbound);
    truck.cost += extra;
    truck.stops.push_back(PlannedStop{destination, true, false});
    truck.stops.push_back(PlannedStop{depot, false, false});
    push_under(truck.packages, id);
}

// put these orders back on their waiting lines.
void Simulation::restore_pending(const vector<int>& ids) {
    for (int i = static_cast<int>(ids.size()) - 1; i >= 0; --i) {
        const Order* order = book_.find(ids[static_cast<size_t>(i)]);
        if (order != nullptr && order->state == PackageState::Pending) {
            book_.requeue(ids[static_cast<size_t>(i)]);
        }
    }
}

// fill idle trucks, and offer one extra order to a truck already out.
void Simulation::dispatch() {
    vector<int> idle;
    for (int i = 0; i < static_cast<int>(trucks_.size()); ++i) {
        if (!trucks_[static_cast<size_t>(i)].on_road) {
            idle.push_back(i);
        }
    }
    sort(idle.begin(), idle.end(), [&](int left, int right) {
        const Truck& a = trucks_[static_cast<size_t>(left)];
        const Truck& b = trucks_[static_cast<size_t>(right)];
        if (a.capacity != b.capacity) {
            return a.capacity > b.capacity;
        }
        return a.id < b.id;
    });

    for (const int index : idle) {
        Truck& truck = trucks_[static_cast<size_t>(index)];
        vector<int> chosen;
        int remaining = truck.capacity;
        while (book_.has_waiting()) {
            const Order* next = book_.peek_next();
            if (next == nullptr || next->weight > remaining) {
                break;
            }
            const int weight = next->weight;
            chosen.push_back(book_.take_next());
            remaining -= weight;
        }
        if (chosen.empty()) {
            continue;
        }
        try {
            plan_route(truck, chosen);
        } catch (...) {
            restore_pending(chosen);
            throw;
        }
    }

    while (book_.has_waiting()) {
        const Order* next = book_.peek_next();
        if (next == nullptr) {
            break;
        }
        const int weight = next->weight;
        Truck* carrier = nullptr;
        for (Truck& truck : trucks_) {
            if (!truck.on_road || !truck.left_depot) {
                continue;
            }
            if (truck.capacity < weight) {
                continue;
            }
            if (carrier == nullptr || truck.id < carrier->id) {
                carrier = &truck;
            }
        }
        if (carrier == nullptr) {
            break;
        }
        const vector<int> chosen = {book_.take_next()};
        try {
            append_order(*carrier, chosen.front());
        } catch (...) {
            restore_pending(chosen);
            throw;
        }
    }
}

// mark a depot stop so the truck comes back for the extra package.
void Simulation::activate_pickup(Truck& truck) {
    if (truck.packages.empty()) {
        throw logic_error("Pickup stop has no package");
    }
    const int id = truck.packages.top();
    const Order* order = book_.find(id);
    if (order == nullptr || order->state != PackageState::Pending) {
        throw logic_error("Pickup stop expected a pending package on top");
    }
    if (order->weight > truck.capacity - truck.load_weight) {
        throw runtime_error("Pickup exceeds truck capacity");
    }
    book_.mark_in_transit(id, time_);
    truck.load_weight += order->weight;
}

// pop packages for this corner and mark them delivered.
void Simulation::deliver_here(Truck& truck, int node) {
    bool delivered = false;
    while (!truck.packages.empty()) {
        const int id = truck.packages.top();
        const Order* order = book_.find(id);
        if (order == nullptr || order->destination != node) {
            break;
        }
        if (order->state != PackageState::InTransit && order->state != PackageState::Delayed) {
            throw logic_error("Delivered a package that is not in transit");
        }
        truck.packages.pop();
        truck.load_weight -= order->weight;
        book_.mark_delivered(id, time_);
        delivered = true;
    }
    if (!delivered) {
        throw logic_error("Delivery stop has no matching package");
    }
    if (truck.load_weight < 0) {
        throw logic_error("Truck load became negative");
    }
}

// finish a leg, then pick up, deliver, or head home.
void Simulation::arrive(Truck& truck) {
    ++truck.next_stop;
    const PlannedStop stop = stop_at(truck, truck.next_stop);
    truck.location = stop.node;
    if (stop.pickup) {
        activate_pickup(truck);
    }
    if (stop.deliver) {
        deliver_here(truck, stop.node);
    }
    if (truck.next_stop + 1 >= static_cast<int>(truck.stops.size())) {
        if (truck.waiting_at_end && truck.location != book_.depot_id()) {
            truck.waiting = true;
            truck.on_road = true;
        } else {
            truck.on_road = false;
            truck.left_depot = false;
            truck.waiting = false;
            truck.waiting_at_end = false;
        }
    }
}

// begin driving the next road on the planned path.
void Simulation::start_leg(Truck& truck) {
    if (truck.waiting) {
        return;
    }
    while (truck.on_road) {
        const int count = static_cast<int>(truck.stops.size());
        if (truck.next_stop + 1 >= count) {
            if (truck.waiting_at_end && truck.location != book_.depot_id()) {
                truck.waiting = true;
                return;
            }
            truck.on_road = false;
            truck.left_depot = false;
            truck.waiting = false;
            return;
        }
        const int from = truck.location;
        const int to = stop_at(truck, truck.next_stop + 1).node;
        if (from == to) {
            arrive(truck);
            continue;
        }
        try {
            truck.leg = path_between(from, to);
        } catch (const runtime_error&) {
            truck.leg.clear();
            truck.leg_at = 0;
            truck.time_left = 0;
            truck.waiting = true;
            return;
        }
        truck.leg_at = 0;
        truck.time_left = 0;
        truck.location = from;
        return;
    }
}

// count down the current road, or wait if it's closed.
void Simulation::drive(Truck& truck) {
    if (!truck.on_road || truck.waiting) {
        return;
    }
    if (truck.leg.empty()) {
        start_leg(truck);
        if (!truck.on_road || truck.waiting || truck.leg.empty()) {
            return;
        }
    }
    if (truck.leg_at + 1 >= static_cast<int>(truck.leg.size())) {
        throw logic_error("Truck leg has no next node");
    }
    if (truck.time_left == 0) {
        const int from = truck.leg[static_cast<size_t>(truck.leg_at)];
        const int to = truck.leg[static_cast<size_t>(truck.leg_at + 1)];
        truck.time_left = city_.road_time(from, to);
    }
    truck.left_depot = true;
    ++truck.traveled;
    --truck.time_left;
    if (truck.time_left > 0) {
        return;
    }
    ++truck.leg_at;
    truck.location = truck.leg[static_cast<size_t>(truck.leg_at)];
    if (truck.leg_at + 1 == static_cast<int>(truck.leg.size())) {
        const int arrived = truck.location;
        truck.leg.clear();
        truck.leg_at = 0;
        truck.time_left = 0;
        const bool at_stop = truck.next_stop + 1 < static_cast<int>(truck.stops.size()) &&
                             stop_at(truck, truck.next_stop + 1).node == arrived;
        if (at_stop) {
            arrive(truck);
        }
        if (truck.hold_after_leg) {
            truck.hold_after_leg = false;
            if (truck.on_road) {
                truck.waiting = true;
            }
        }
    }
}

// tick the clock and move every truck one minute.
void Simulation::step() {
    ++time_;
    book_.set_time(time_);
    for (Truck& truck : trucks_) {
        drive(truck);
    }
}

// copy each truck into a report the ui can draw.
vector<TruckReport> Simulation::reports() const {
    vector<TruckReport> out;
    for (const Truck& truck : trucks_) {
        TruckReport report;
        report.id = truck.id;
        report.capacity = truck.capacity;
        report.location = truck.location;
        report.on_road = truck.on_road;
        report.cost = truck.cost;
        report.load_weight = truck.load_weight;
        if (truck.time_left > 0 && !truck.leg.empty() &&
            truck.leg_at + 1 < static_cast<int>(truck.leg.size())) {
            const int from = truck.leg[static_cast<size_t>(truck.leg_at)];
            const int toward = truck.leg[static_cast<size_t>(truck.leg_at + 1)];
            report.location = from;
            report.toward = toward;
        report.edge_left = truck.time_left;
        report.edge_time = city_.road_time(from, toward);
        }
        report.waiting = truck.waiting;
        report.path = truck.planned_path;
        for (const PlannedStop& stop : truck.stops) {
            report.stops.push_back(stop.node);
        }
        Stack<int> copy = truck.packages;
        while (!copy.empty()) {
            report.packages_top_to_bottom.push_back(copy.pop());
        }
        out.push_back(move(report));
    }
    return out;
}

// remember nearest neighbour or 2-opt for the next dispatch.
void Simulation::set_route_method(RouteMethod method) { method_ = method; }

// drop every cached shortest-path map.
void Simulation::clear_cache() {
    for (CacheEntry& entry : cache_) {
        entry.ready = false;
    }
}

// bfs on the live road flags.
bool Simulation::reachable(int from, int to) {
    if (from == to) {
        return true;
    }
    const CacheEntry& map = routes_from(from);
    return map.distance[static_cast<size_t>(to)] != numeric_limits<long long>::max();
}

// join the shortest paths between consecutive stops.
vector<int> Simulation::tour_path(const vector<int>& destinations) {
    vector<int> path;
    int current = book_.depot_id();
    for (const int node : destinations) {
        extend_path(path, path_between(current, node));
        current = node;
    }
    if (!destinations.empty()) {
        extend_path(path, path_between(current, book_.depot_id()));
    }
    return path;
}

// change the road, clear the cache, and reroute trucks.
void Simulation::set_road_open(int from, int to, bool open) {
    city_.set_road_open(from, to, open);
    clear_cache();
    for (Truck& truck : trucks_) {
        if (truck.on_road) {
            reroute(truck);
        }
    }
}

// rebuild what's left of this truck's trip.
void Simulation::reroute(Truck& truck) {
    const long long old_cost = truck.cost;
    const vector<int> old_path = truck.planned_path;

    int origin = truck.location;
    bool finishing = false;
    int finish_from = -1;
    int finish_to = -1;
    int finish_left = 0;
    if (truck.time_left > 0 && !truck.leg.empty() &&
        truck.leg_at + 1 < static_cast<int>(truck.leg.size())) {
        finishing = true;
        finish_from = truck.leg[static_cast<size_t>(truck.leg_at)];
        finish_to = truck.leg[static_cast<size_t>(truck.leg_at + 1)];
        finish_left = truck.time_left;
        origin = finish_to;
    } else if (!truck.leg.empty() && truck.leg_at < static_cast<int>(truck.leg.size())) {
        origin = truck.leg[static_cast<size_t>(truck.leg_at)];
        truck.location = origin;
    }

    struct Work {
        PlannedStop stop;
        vector<int> ids;
    };
    vector<int> cargo;
    {
        Stack<int> copy = truck.packages;
        while (!copy.empty()) {
            cargo.push_back(copy.pop());
        }
    }

    vector<Work> future;
    int index = 0;
    for (const PlannedStop& stop : truck.stops) {
        if (index > truck.next_stop) {
            future.push_back(Work{stop, {}});
        }
        ++index;
    }
    if (!future.empty() && !future.back().stop.deliver && !future.back().stop.pickup) {
        future.pop_back();
    }
    for (Work& work : future) {
        if (!work.stop.deliver) {
            continue;
        }
        for (const int id : cargo) {
            const Order* order = book_.find(id);
            if (order != nullptr && order->destination == work.stop.node &&
                order->state != PackageState::Pending) {
                work.ids.push_back(id);
            }
        }
    }
    vector<int> pending_ids;
    for (const int id : cargo) {
        const Order* order = book_.find(id);
        if (order != nullptr && order->state == PackageState::Pending) {
            pending_ids.push_back(id);
        }
    }
    size_t pending_at = 0;
    for (Work& work : future) {
        if (!work.stop.pickup || pending_at >= pending_ids.size()) {
            continue;
        }
        work.ids.push_back(pending_ids[pending_at]);
        ++pending_at;
    }

    auto place = [&](vector<Work>& kept, vector<Work>& later) {
        int cursor = origin;
        for (const Work& work : future) {
            if (reachable(cursor, work.stop.node)) {
                kept.push_back(work);
                cursor = work.stop.node;
            } else {
                later.push_back(work);
            }
        }
    };
    vector<Work> first_kept;
    vector<Work> later;
    place(first_kept, later);
    int cursor = first_kept.empty() ? origin : first_kept.back().stop.node;
    vector<Work> kept = move(first_kept);
    vector<Work> never;
    for (const Work& work : later) {
        if (reachable(cursor, work.stop.node)) {
            kept.push_back(work);
            cursor = work.stop.node;
            for (const int id : work.ids) {
                const Order* order = book_.find(id);
                if (order != nullptr && order->state == PackageState::InTransit) {
                    book_.mark_delayed(id);
                }
            }
        } else {
            never.push_back(work);
        }
    }

    vector<char> dropped(cargo.size(), 0);
    auto drop_id = [&](int id) {
        bool already = false;
        for (size_t i = 0; i < cargo.size(); ++i) {
            if (cargo[i] == id) {
                if (dropped[i] != 0) {
                    already = true;
                }
                dropped[i] = 1;
            }
        }
        if (!already) {
            book_.return_pending(id);
        }
    };
    for (const Work& work : never) {
        for (const int id : work.ids) {
            drop_id(id);
        }
    }

    const int depot = book_.depot_id();
    const bool home_open = reachable(cursor, depot);
    truck.waiting_at_end = !home_open && cursor != depot;
    if (home_open && cursor != depot) {
        kept.push_back(Work{PlannedStop{depot, false, false}, {}});
    }

    LinkedList<PlannedStop> rebuilt;
    int seen = 0;
    for (const PlannedStop& stop : truck.stops) {
        if (seen <= truck.next_stop) {
            rebuilt.push_back(stop);
        }
        ++seen;
    }
    for (const Work& work : kept) {
        if (work.stop.pickup) {
            bool still = false;
            for (const int id : work.ids) {
                bool gone = false;
                for (size_t i = 0; i < cargo.size(); ++i) {
                    if (cargo[i] == id && dropped[i] != 0) {
                        gone = true;
                    }
                }
                if (!gone) {
                    still = true;
                }
            }
            if (!still && !work.ids.empty()) {
                continue;
            }
        }
        rebuilt.push_back(work.stop);
    }
    truck.stops = move(rebuilt);

    truck.packages.clear();
    for (int s = static_cast<int>(kept.size()) - 1; s >= 0; --s) {
        const Work& work = kept[static_cast<size_t>(s)];
        for (int i = static_cast<int>(work.ids.size()) - 1; i >= 0; --i) {
            const int id = work.ids[static_cast<size_t>(i)];
            bool gone = false;
            for (size_t c = 0; c < cargo.size(); ++c) {
                if (cargo[c] == id && dropped[c] != 0) {
                    gone = true;
                }
            }
            if (!gone) {
                truck.packages.push(id);
            }
        }
    }
    int load = 0;
    {
        Stack<int> copy = truck.packages;
        while (!copy.empty()) {
            const Order* order = book_.find(copy.pop());
            if (order != nullptr && order->state != PackageState::Pending) {
                load += order->weight;
            }
        }
    }
    truck.load_weight = load;

    vector<int> path;
    int walk = origin;
    if (finishing) {
        path.push_back(finish_from);
        path.push_back(finish_to);
        walk = finish_to;
    }
    bool path_ok = true;
    for (const Work& work : kept) {
        if (walk == work.stop.node) {
            if (path.empty()) {
                path.push_back(walk);
            }
            continue;
        }
        if (!reachable(walk, work.stop.node)) {
            path_ok = false;
            break;
        }
        const vector<int> leg = path_between(walk, work.stop.node);
        if (path.empty()) {
            path = leg;
        } else {
            extend_path(path, leg);
        }
        walk = work.stop.node;
    }
    if (path.empty()) {
        path.push_back(truck.location);
    }
    truck.planned_path = move(path);

    long long remaining = finishing ? finish_left : 0;
    int cost_at = origin;
    if (path_ok) {
        for (const Work& work : kept) {
            if (cost_at != work.stop.node) {
                remaining += distance_between(cost_at, work.stop.node);
                cost_at = work.stop.node;
            }
        }
    }
    truck.cost = truck.traveled + remaining;

    truck.waiting = false;
    truck.hold_after_leg = false;
    if (finishing) {
        truck.leg = {finish_from, finish_to};
        truck.leg_at = 0;
        truck.time_left = finish_left;
        truck.location = finish_from;
        if (!path_ok || (kept.empty() && !home_open)) {
            truck.hold_after_leg = true;
        }
    } else if (kept.empty() && truck.location == depot) {
        truck.on_road = false;
        truck.left_depot = false;
        truck.leg.clear();
        truck.leg_at = 0;
        truck.time_left = 0;
        truck.waiting = false;
    } else if (!path_ok || (kept.empty() && !home_open)) {
        truck.leg.clear();
        truck.leg_at = 0;
        truck.time_left = 0;
        truck.waiting = true;
        truck.on_road = true;
    } else {
        truck.leg.clear();
        truck.leg_at = 0;
        truck.time_left = 0;
    }

    const bool same_path = old_path == truck.planned_path;
    if (!same_path || old_cost != truck.cost || !never.empty() || truck.waiting) {
        const int id = truck.packages.empty() ? 0 : truck.packages.top();
        book_.log_event(id, LogKind::Rerouted,
                        "truck " + to_string(truck.id) + " cost " + to_string(old_cost) +
                            " to " + to_string(truck.cost));
    }
}

// count cache entries that are already filled.
int Simulation::cached_sources() const {
    int count = 0;
    for (const CacheEntry& entry : cache_) {
        if (entry.ready) {
            ++count;
        }
    }
    return count;
}

}  // namespace delivery
