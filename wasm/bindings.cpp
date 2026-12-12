#include "session.hpp"

#include <emscripten/bind.h>

#include <cstdint>
#include <string>

namespace {

delivery::WebSession& session() {
    static delivery::WebSession instance;
    return instance;
}

std::string load_demo(const std::string& map_text, const std::string& orders_text, int capacity) {
    return session().load_demo(map_text, orders_text, capacity);
}

std::string generate(unsigned int seed, int nodes, int orders, int capacity) {
    return session().generate(static_cast<std::uint32_t>(seed), nodes, orders, capacity);
}

std::string add_truck(int capacity) { return session().add_truck(capacity); }

std::string add_order(const std::string& sender, const std::string& recipient, int weight, int priority,
                      int destination) {
    return session().add_order(sender, recipient, weight, priority, destination);
}

std::string load_orders(const std::string& text) { return session().load_orders(text); }

std::string dispatch_orders() { return session().dispatch(); }

std::string step_once() { return session().step(); }

std::string set_method(int method) { return session().set_method(method); }

std::string set_road(int from, int to, bool open) { return session().set_road(from, to, open); }

std::string reset_session() { return session().reset(); }

std::string snapshot() { return session().snapshot(); }

}  // namespace

int main() { return 0; }

EMSCRIPTEN_BINDINGS(delivery_web) {
    emscripten::function("loadDemo", &load_demo);
    emscripten::function("generateCity", &generate);
    emscripten::function("addTruck", &add_truck);
    emscripten::function("addOrder", &add_order);
    emscripten::function("loadOrders", &load_orders);
    emscripten::function("dispatch", &dispatch_orders);
    emscripten::function("step", &step_once);
    emscripten::function("setMethod", &set_method);
    emscripten::function("setRoad", &set_road);
    emscripten::function("reset", &reset_session);
    emscripten::function("snapshot", &snapshot);
}
