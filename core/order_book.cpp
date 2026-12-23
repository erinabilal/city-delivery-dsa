#include "order_book.hpp"

#include "city_graph.hpp"

#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>


using namespace std;
namespace delivery {
namespace {

// throw an order error, with a line number when we have one.
[[noreturn]] void fail_order(int line, const string& message) {
    if (line > 0) {
        throw runtime_error("Order line " + to_string(line) + ": " + message);
    }
    throw runtime_error(message);
}

// cut spaces off both ends.
void trim(string& text) {
    size_t begin = 0;
    while (begin < text.size() &&
           isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    size_t end = text.size();
    while (end > begin &&
           isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    text = text.substr(begin, end - begin);
}

// true if the line is empty or only spaces.
bool blank(const string& text) {
    for (char ch : text) {
        if (isspace(static_cast<unsigned char>(ch)) == 0) {
            return false;
        }
    }
    return true;
}

// read a whole integer token.
bool parse_i32(const string& token, int& out) {
    if (token.empty()) {
        return false;
    }
    try {
        size_t used = 0;
        const long long value = stoll(token, &used, 10);
        if (used != token.size()) {
            return false;
        }
        if (value < numeric_limits<int>::min() || value > numeric_limits<int>::max()) {
            return false;
        }
        out = static_cast<int>(value);
        return true;
    } catch (const exception&) {
        return false;
    }
}

}  // namespace

// remember the city and check that the depot id exists.
OrderBook::OrderBook(const CityGraph& city, int depot_id) : city_(&city), depot_id_(depot_id) {
    if (depot_id < 0 || depot_id >= city.node_count()) {
        throw out_of_range("Depot id " + to_string(depot_id) + " is not in the map");
    }
}

// move the clock forward. going backwards is refused.
void OrderBook::set_time(int time) {
    if (time < time_) {
        throw runtime_error("Simulation time cannot move backwards");
    }
    time_ = time;
}

// trim names, check weight and destination, then bfs from the depot.
OrderBook::Fields OrderBook::validate(const string& sender, const string& recipient, int weight,
                                      int priority, int destination, int line) const {
    string clean_sender = sender;
    string clean_recipient = recipient;
    trim(clean_sender);
    trim(clean_recipient);
    if (clean_sender.empty()) {
        fail_order(line, "sender is empty");
    }
    if (clean_recipient.empty()) {
        fail_order(line, "recipient is empty");
    }
    if (weight <= 0) {
        fail_order(line, "weight must be positive");
    }
    if (priority < 0) {
        fail_order(line, "priority must be zero or positive");
    }
    if (destination < 0 || destination >= city_->node_count()) {
        fail_order(line, "destination is not in the map");
    }
    if (!city_->bfs_reachable(depot_id_, destination)) {
        fail_order(line, "destination is not reachable from the depot");
    }
    Fields fields;
    fields.sender = move(clean_sender);
    fields.recipient = move(clean_recipient);
    fields.weight = weight;
    fields.priority = priority;
    fields.destination = destination;
    return fields;
}

// expect sender,recipient,weight,priority,destination.
OrderBook::Fields OrderBook::parse_line(const string& line, int line_number) const {
    vector<string> parts;
    string part;
    istringstream row(line);
    while (getline(row, part, ',')) {
        trim(part);
        parts.push_back(move(part));
    }
    if (parts.size() != 5) {
        fail_order(line_number, "expected sender, recipient, weight, priority, destination");
    }
    int weight = 0;
    int priority = 0;
    int destination = 0;
    if (!parse_i32(parts[2], weight) || !parse_i32(parts[3], priority) ||
        !parse_i32(parts[4], destination)) {
        fail_order(line_number, "weight, priority, and destination must be integers");
    }
    return validate(parts[0], parts[1], weight, priority, destination, line_number);
}

// give the order the next id, store it in the avl tree, and queue it.
int OrderBook::insert(const Fields& fields) {
    Order order;
    order.tracking_id = next_id_;
    order.arrival_number = next_id_;
    order.sender = fields.sender;
    order.recipient = fields.recipient;
    order.weight = fields.weight;
    order.priority = fields.priority;
    order.destination = fields.destination;
    order.express = fields.priority > 0;
    order.state = PackageState::Pending;
    order.created_at = time_;
    order.in_transit_at = kTimeUnset;
    order.delivered_at = kTimeUnset;

    const int id = order.tracking_id;
    if (!orders_.insert(id, order)) {
        throw logic_error("tracking id already exists");
    }
    ++next_id_;
    if (order.express) {
        express_.push(ExpressKey{order.priority, order.arrival_number, id});
    } else {
        normal_.push(id);
    }
    append_log(id, LogKind::Accepted, order.express ? "express" : "normal");
    return id;
}

// add one log entry at the back of the linked list.
void OrderBook::append_log(int tracking_id, LogKind kind, const string& note) {
    log_.push_back(LogEntry{time_, tracking_id, kind, note});
}

// validate, then insert. returns the new tracking id.
int OrderBook::accept(const string& sender, const string& recipient, int weight, int priority,
                      int destination) {
    const Fields fields = validate(sender, recipient, weight, priority, destination, 0);
    return insert(fields);
}

// parse every line first, then insert the batch only if all of them are fine.
void OrderBook::load_text(const string& text) {
    vector<Fields> batch;
    istringstream in(text);
    string line;
    int line_number = 0;
    while (getline(in, line)) {
        ++line_number;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (blank(line)) {
            continue;
        }
        batch.push_back(parse_line(line, line_number));
    }
    for (const Fields& fields : batch) {
        insert(fields);
    }
}

// read the file into a string and load that.
void OrderBook::load_file(const string& path) {
    ifstream in(path);
    if (!in) {
        throw runtime_error("Cannot open order file: " + path);
    }
    ostringstream buffer;
    buffer << in.rdbuf();
    load_text(buffer.str());
}

// avl lookup by tracking id.
const Order* OrderBook::find(int tracking_id) const {
    return orders_.find(tracking_id);
}

// something is waiting if either line is non-empty.
bool OrderBook::has_waiting() const {
    return !express_.empty() || !normal_.empty();
}

// express heap first, otherwise the front of the normal queue.
const Order* OrderBook::peek_next() const {
    if (!express_.empty()) {
        return find(express_.top().tracking_id);
    }
    if (!normal_.empty()) {
        return find(normal_.front());
    }
    return nullptr;
}

// pending becomes in transit, and the time is logged.
void OrderBook::mark_in_transit(int tracking_id, int time) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw runtime_error("Unknown tracking id " + to_string(tracking_id));
    }
    if (order->state != PackageState::Pending) {
        throw runtime_error("Order " + to_string(tracking_id) + " is not pending");
    }
    order->state = PackageState::InTransit;
    order->in_transit_at = time;
    append_log(tracking_id, LogKind::InTransit, "in transit");
}

// in transit or delayed becomes delivered.
void OrderBook::mark_delivered(int tracking_id, int time) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw runtime_error("Unknown tracking id " + to_string(tracking_id));
    }
    if (order->state != PackageState::InTransit && order->state != PackageState::Delayed) {
        throw runtime_error("Order " + to_string(tracking_id) + " is not in transit");
    }
    order->state = PackageState::Delivered;
    order->delivered_at = time;
    append_log(tracking_id, LogKind::Delivered, "delivered");
}

// mark a package delayed and log it.
void OrderBook::mark_delayed(int tracking_id) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw runtime_error("Unknown tracking id " + to_string(tracking_id));
    }
    if (order->state == PackageState::Delayed) {
        return;
    }
    if (order->state != PackageState::InTransit) {
        throw runtime_error("Order " + to_string(tracking_id) + " is not in transit");
    }
    order->state = PackageState::Delayed;
    append_log(tracking_id, LogKind::Delayed, "delayed");
}

// take the package off the truck and put the order back in line.
void OrderBook::return_pending(int tracking_id) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw runtime_error("Unknown tracking id " + to_string(tracking_id));
    }
    if (order->state == PackageState::Delivered) {
        throw runtime_error("Order " + to_string(tracking_id) + " is already delivered");
    }
    if (order->state != PackageState::Pending) {
        order->state = PackageState::Pending;
        append_log(tracking_id, LogKind::Rerouted, "returned");
    }
    requeue(tracking_id);
}

// write a custom log line, used when a route changes.
void OrderBook::log_event(int tracking_id, LogKind kind, const string& note) {
    append_log(tracking_id, kind, note);
}

// pop the next waiting id. express before normal.
int OrderBook::take_next() {
    int id = 0;
    const char* note = "normal";
    if (!express_.empty()) {
        id = express_.pop().tracking_id;
        note = "express";
    } else if (!normal_.empty()) {
        id = normal_.pop();
    } else {
        throw runtime_error("No orders are waiting");
    }
    if (find(id) == nullptr) {
        throw logic_error("waiting order is missing from the tracking tree");
    }
    append_log(id, LogKind::Selected, note);
    return id;
}

// put a pending order back so a failed route doesn't drop it.
void OrderBook::requeue(int tracking_id) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw runtime_error("Unknown tracking id " + to_string(tracking_id));
    }
    if (order->state != PackageState::Pending) {
        throw runtime_error("Order " + to_string(tracking_id) + " is not pending");
    }
    if (order->express) {
        express_.push(ExpressKey{order->priority, order->arrival_number, order->tracking_id});
        return;
    }
    Queue<int> line;
    line.push(tracking_id);
    while (!normal_.empty()) {
        line.push(normal_.pop());
    }
    normal_ = move(line);
}

}  // namespace delivery
