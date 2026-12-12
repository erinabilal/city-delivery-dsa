#include "order_book.hpp"

#include "city_graph.hpp"

#include <cctype>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace delivery {
namespace {

[[noreturn]] void fail_order(int line, const std::string& message) {
    if (line > 0) {
        throw std::runtime_error("Order line " + std::to_string(line) + ": " + message);
    }
    throw std::runtime_error(message);
}

void trim(std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    text = text.substr(begin, end - begin);
}

bool blank(const std::string& text) {
    for (char ch : text) {
        if (std::isspace(static_cast<unsigned char>(ch)) == 0) {
            return false;
        }
    }
    return true;
}

bool parse_i32(const std::string& token, int& out) {
    if (token.empty()) {
        return false;
    }
    try {
        std::size_t used = 0;
        const long long value = std::stoll(token, &used, 10);
        if (used != token.size()) {
            return false;
        }
        if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            return false;
        }
        out = static_cast<int>(value);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

}  // namespace

OrderBook::OrderBook(const CityGraph& city, int depot_id) : city_(&city), depot_id_(depot_id) {
    if (depot_id < 0 || depot_id >= city.node_count()) {
        throw std::out_of_range("Depot id " + std::to_string(depot_id) + " is not in the map");
    }
}

void OrderBook::set_time(int time) {
    if (time < time_) {
        throw std::runtime_error("Simulation time cannot move backwards");
    }
    time_ = time;
}

OrderBook::Fields OrderBook::validate(const std::string& sender, const std::string& recipient, int weight,
                                      int priority, int destination, int line) const {
    std::string clean_sender = sender;
    std::string clean_recipient = recipient;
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
    fields.sender = std::move(clean_sender);
    fields.recipient = std::move(clean_recipient);
    fields.weight = weight;
    fields.priority = priority;
    fields.destination = destination;
    return fields;
}

OrderBook::Fields OrderBook::parse_line(const std::string& line, int line_number) const {
    std::vector<std::string> parts;
    std::string part;
    std::istringstream row(line);
    while (std::getline(row, part, ',')) {
        trim(part);
        parts.push_back(std::move(part));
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
        throw std::logic_error("tracking id already exists");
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

void OrderBook::append_log(int tracking_id, LogKind kind, const std::string& note) {
    log_.push_back(LogEntry{time_, tracking_id, kind, note});
}

int OrderBook::accept(const std::string& sender, const std::string& recipient, int weight, int priority,
                      int destination) {
    const Fields fields = validate(sender, recipient, weight, priority, destination, 0);
    return insert(fields);
}

void OrderBook::load_text(const std::string& text) {
    std::vector<Fields> batch;
    std::istringstream in(text);
    std::string line;
    int line_number = 0;
    while (std::getline(in, line)) {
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

void OrderBook::load_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Cannot open order file: " + path);
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    load_text(buffer.str());
}

const Order* OrderBook::find(int tracking_id) const {
    return orders_.find(tracking_id);
}

bool OrderBook::has_waiting() const {
    return !express_.empty() || !normal_.empty();
}

const Order* OrderBook::peek_next() const {
    if (!express_.empty()) {
        return find(express_.top().tracking_id);
    }
    if (!normal_.empty()) {
        return find(normal_.front());
    }
    return nullptr;
}

void OrderBook::mark_in_transit(int tracking_id, int time) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw std::runtime_error("Unknown tracking id " + std::to_string(tracking_id));
    }
    if (order->state != PackageState::Pending) {
        throw std::runtime_error("Order " + std::to_string(tracking_id) + " is not pending");
    }
    order->state = PackageState::InTransit;
    order->in_transit_at = time;
    append_log(tracking_id, LogKind::InTransit, "in transit");
}

void OrderBook::mark_delivered(int tracking_id, int time) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw std::runtime_error("Unknown tracking id " + std::to_string(tracking_id));
    }
    if (order->state != PackageState::InTransit && order->state != PackageState::Delayed) {
        throw std::runtime_error("Order " + std::to_string(tracking_id) + " is not in transit");
    }
    order->state = PackageState::Delivered;
    order->delivered_at = time;
    append_log(tracking_id, LogKind::Delivered, "delivered");
}

void OrderBook::mark_delayed(int tracking_id) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw std::runtime_error("Unknown tracking id " + std::to_string(tracking_id));
    }
    if (order->state == PackageState::Delayed) {
        return;
    }
    if (order->state != PackageState::InTransit) {
        throw std::runtime_error("Order " + std::to_string(tracking_id) + " is not in transit");
    }
    order->state = PackageState::Delayed;
    append_log(tracking_id, LogKind::Delayed, "delayed");
}

void OrderBook::return_pending(int tracking_id) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw std::runtime_error("Unknown tracking id " + std::to_string(tracking_id));
    }
    if (order->state == PackageState::Delivered) {
        throw std::runtime_error("Order " + std::to_string(tracking_id) + " is already delivered");
    }
    if (order->state != PackageState::Pending) {
        order->state = PackageState::Pending;
        append_log(tracking_id, LogKind::Rerouted, "returned");
    }
    requeue(tracking_id);
}

void OrderBook::log_event(int tracking_id, LogKind kind, const std::string& note) {
    append_log(tracking_id, kind, note);
}

int OrderBook::take_next() {
    int id = 0;
    const char* note = "normal";
    if (!express_.empty()) {
        id = express_.pop().tracking_id;
        note = "express";
    } else if (!normal_.empty()) {
        id = normal_.pop();
    } else {
        throw std::runtime_error("No orders are waiting");
    }
    if (find(id) == nullptr) {
        throw std::logic_error("waiting order is missing from the tracking tree");
    }
    append_log(id, LogKind::Selected, note);
    return id;
}

void OrderBook::requeue(int tracking_id) {
    Order* order = orders_.find(tracking_id);
    if (order == nullptr) {
        throw std::runtime_error("Unknown tracking id " + std::to_string(tracking_id));
    }
    if (order->state != PackageState::Pending) {
        throw std::runtime_error("Order " + std::to_string(tracking_id) + " is not pending");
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
    normal_ = std::move(line);
}

}  // namespace delivery
