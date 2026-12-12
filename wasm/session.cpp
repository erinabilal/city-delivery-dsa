#include "session.hpp"

#include "generator.hpp"
#include "order.hpp"

#include <cmath>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace delivery {
namespace {

void append_escaped(std::string& out, const std::string& text) {
    out.push_back('"');
    for (unsigned char ch : text) {
        switch (ch) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (ch < 0x20) {
                const std::string kHex = "0123456789abcdef";
                out += "\\u00";
                out.push_back(kHex[static_cast<std::size_t>(ch >> 4)]);
                out.push_back(kHex[static_cast<std::size_t>(ch & 0x0f)]);
            } else {
                out.push_back(static_cast<char>(ch));
            }
            break;
        }
    }
    out.push_back('"');
}

void append_coord(std::string& out, double value) {
    if (std::isfinite(value) && std::floor(value) == value && std::abs(value) < 1.0e15) {
        out += std::to_string(static_cast<long long>(value));
        return;
    }
    std::ostringstream stream;
    stream.precision(8);
    stream << value;
    out += stream.str();
}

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

void append_int_list(std::string& out, const std::vector<int>& values) {
    out.push_back('[');
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) {
            out.push_back(',');
        }
        out += std::to_string(values[i]);
    }
    out.push_back(']');
}

void append_quote(std::string& out, const RouteQuote& quote) {
    out += "{\"cost\":";
    out += std::to_string(quote.cost);
    out += ",\"milliseconds\":";
    append_coord(out, quote.milliseconds);
    out += ",\"stops\":";
    append_int_list(out, quote.stops);
    out += ",\"path\":";
    append_int_list(out, quote.path);
    out.push_back('}');
}

void append_comparison(std::string& out, const RouteComparison& both) {
    out += "{\"ready\":";
    out += both.ready ? "true" : "false";
    out += ",\"nearest\":";
    append_quote(out, both.nearest);
    out += ",\"twoOpt\":";
    append_quote(out, both.two_opt);
    out.push_back('}');
}

}  // namespace

std::string WebSession::fail(const std::string& message) const {
    std::string out = "{\"ok\":false,\"error\":";
    append_escaped(out, message);
    out += "}";
    return out;
}

std::string WebSession::snapshot() const {
    if (!sim_) {
        return "{\"ok\":true,\"ready\":false,\"time\":0,\"depot\":0,\"depotName\":\"\","
               "\"nodes\":[],\"roads\":[],\"trucks\":[],\"orders\":[],\"log\":[],"
               "\"waitingExpress\":0,\"waitingNormal\":0,\"method\":0,"
               "\"comparison\":{\"ready\":false,"
               "\"nearest\":{\"cost\":0,\"milliseconds\":0,\"stops\":[],\"path\":[]},"
               "\"twoOpt\":{\"cost\":0,\"milliseconds\":0,\"stops\":[],\"path\":[]}},"
               "\"error\":\"\"}";
    }

    const CityGraph& city = sim_->city();
    std::string out;
    out.reserve(static_cast<std::size_t>(city.node_count()) * 64 +
                static_cast<std::size_t>(city.road_count()) * 40);
    out += "{\"ok\":true,\"ready\":true,\"time\":";
    out += std::to_string(sim_->time());
    out += ",\"depot\":";
    out += std::to_string(sim_->depot_id());
    out += ",\"depotName\":";
    append_escaped(out, city.node(sim_->depot_id()).name);
    out += ",\"nodes\":[";
    for (int id = 0; id < city.node_count(); ++id) {
        if (id != 0) {
            out.push_back(',');
        }
        const CityNode& node = city.node(id);
        out += "{\"id\":";
        out += std::to_string(node.id);
        out += ",\"x\":";
        append_coord(out, node.x);
        out += ",\"y\":";
        append_coord(out, node.y);
        out += ",\"name\":";
        append_escaped(out, node.name);
        out.push_back('}');
    }
    out += "],\"roads\":[";
    bool first_road = true;
    for (int from = 0; from < city.node_count(); ++from) {
        for (const Road& road : city.roads_from(from)) {
            if (road.to < from) {
                continue;
            }
            if (!first_road) {
                out.push_back(',');
            }
            first_road = false;
            out += "{\"from\":";
            out += std::to_string(from);
            out += ",\"to\":";
            out += std::to_string(road.to);
            out += ",\"time\":";
            out += std::to_string(road.travel_time);
            out += ",\"open\":";
            out += road.open ? "true" : "false";
            out.push_back('}');
        }
    }
    out += "],\"trucks\":[";
    const std::vector<TruckReport> trucks = sim_->reports();
    for (std::size_t i = 0; i < trucks.size(); ++i) {
        if (i != 0) {
            out.push_back(',');
        }
        const TruckReport& truck = trucks[i];
        out += "{\"id\":";
        out += std::to_string(truck.id);
        out += ",\"capacity\":";
        out += std::to_string(truck.capacity);
        out += ",\"location\":";
        out += std::to_string(truck.location);
        out += ",\"onRoad\":";
        out += truck.on_road ? "true" : "false";
        out += ",\"waiting\":";
        out += truck.waiting ? "true" : "false";
        out += ",\"load\":";
        out += std::to_string(truck.load_weight);
        out += ",\"cost\":";
        out += std::to_string(truck.cost);
        out += ",\"toward\":";
        out += std::to_string(truck.toward);
        out += ",\"edgeTime\":";
        out += std::to_string(truck.edge_time);
        out += ",\"edgeLeft\":";
        out += std::to_string(truck.edge_left);
        out += ",\"stops\":";
        append_int_list(out, truck.stops);
        out += ",\"path\":";
        append_int_list(out, truck.path);
        out += ",\"stack\":";
        append_int_list(out, truck.packages_top_to_bottom);
        out.push_back('}');
    }
    out += "],\"orders\":[";
    const int order_count = sim_->orders().order_count();
    bool first_order = true;
    for (int id = 1; id <= order_count; ++id) {
        const Order* order = sim_->orders().find(id);
        if (order == nullptr) {
            continue;
        }
        if (!first_order) {
            out.push_back(',');
        }
        first_order = false;
        out += "{\"id\":";
        out += std::to_string(order->tracking_id);
        out += ",\"sender\":";
        append_escaped(out, order->sender);
        out += ",\"recipient\":";
        append_escaped(out, order->recipient);
        out += ",\"weight\":";
        out += std::to_string(order->weight);
        out += ",\"priority\":";
        out += std::to_string(order->priority);
        out += ",\"dest\":";
        out += std::to_string(order->destination);
        out += ",\"state\":";
        append_escaped(out, state_name(order->state));
        out += ",\"created\":";
        out += std::to_string(order->created_at);
        out += ",\"inTransit\":";
        out += order->in_transit_at == kTimeUnset ? "null" : std::to_string(order->in_transit_at);
        out += ",\"delivered\":";
        out += order->delivered_at == kTimeUnset ? "null" : std::to_string(order->delivered_at);
        out.push_back('}');
    }
    out += "],\"log\":[";
    bool first_log = true;
    for (const LogEntry& entry : sim_->orders().log()) {
        if (!first_log) {
            out.push_back(',');
        }
        first_log = false;
        out += "{\"time\":";
        out += std::to_string(entry.time);
        out += ",\"id\":";
        out += std::to_string(entry.tracking_id);
        out += ",\"event\":";
        append_escaped(out, log_kind_name(entry.kind));
        out += ",\"note\":";
        append_escaped(out, entry.note);
        out.push_back('}');
    }
    out += "],\"waitingExpress\":";
    out += std::to_string(sim_->orders().express_waiting());
    out += ",\"waitingNormal\":";
    out += std::to_string(sim_->orders().normal_waiting());
    out += ",\"method\":";
    out += sim_->route_method() == RouteMethod::TwoOpt ? "1" : "0";
    out += ",\"comparison\":";
    append_comparison(out, sim_->comparison());
    out += ",\"error\":\"\"}";
    return out;
}

std::string WebSession::load_demo(const std::string& map_text, const std::string& orders_text,
                                  int capacity) {
    try {
        auto next = std::make_unique<Simulation>(CityGraph::from_text(map_text), 0);
        next->add_truck(capacity);
        if (!orders_text.empty()) {
            next->load_orders_text(orders_text);
        }
        Recipe recipe;
        recipe.map_text = map_text;
        recipe.orders_text = orders_text;
        recipe.capacity = capacity;
        sim_ = std::move(next);
        recipe_ = std::move(recipe);
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::generate(std::uint32_t seed, int nodes, int orders, int capacity) {
    try {
        const GeneratedCity city = generate_city(seed, nodes, orders);
        auto next = std::make_unique<Simulation>(CityGraph::from_text(city.map_text), 0);
        next->add_truck(capacity);
        if (!city.orders_text.empty()) {
            next->load_orders_text(city.orders_text);
        }
        Recipe recipe;
        recipe.generated = true;
        recipe.map_text = city.map_text;
        recipe.orders_text = city.orders_text;
        recipe.capacity = capacity;
        recipe.seed = seed;
        recipe.nodes = nodes;
        recipe.orders = orders;
        sim_ = std::move(next);
        recipe_ = std::move(recipe);
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::add_truck(int capacity) {
    if (!sim_) {
        return fail("Load a map first.");
    }
    try {
        sim_->add_truck(capacity);
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::add_order(const std::string& sender, const std::string& recipient, int weight,
                                  int priority, int destination) {
    if (!sim_) {
        return fail("Load a map first.");
    }
    try {
        sim_->accept_order(sender, recipient, weight, priority, destination);
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::load_orders(const std::string& text) {
    if (!sim_) {
        return fail("Load a map first.");
    }
    try {
        sim_->load_orders_text(text);
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::dispatch() {
    if (!sim_) {
        return fail("Load a map first.");
    }
    try {
        sim_->dispatch();
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::step() {
    if (!sim_) {
        return fail("Load a map first.");
    }
    try {
        sim_->step();
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::set_method(int method) {
    if (!sim_) {
        return fail("Load a map first.");
    }
    if (method == 0) {
        sim_->set_route_method(RouteMethod::NearestNeighbour);
    } else if (method == 1) {
        sim_->set_route_method(RouteMethod::TwoOpt);
    } else {
        return fail("Choose nearest neighbour or 2-opt.");
    }
    return snapshot();
}

std::string WebSession::set_road(int from, int to, bool open) {
    if (!sim_) {
        return fail("Load a map first.");
    }
    try {
        sim_->set_road_open(from, to, open);
        return snapshot();
    } catch (const std::exception& ex) {
        return fail(ex.what());
    }
}

std::string WebSession::reset() {
    if (recipe_.capacity == 0) {
        return fail("Load a map first.");
    }
    if (recipe_.generated) {
        return generate(recipe_.seed, recipe_.nodes, recipe_.orders, recipe_.capacity);
    }
    return load_demo(recipe_.map_text, recipe_.orders_text, recipe_.capacity);
}

}  // namespace delivery
