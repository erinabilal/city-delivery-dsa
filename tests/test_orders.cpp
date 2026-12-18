#include "doctest.h"

#include "city_graph.hpp"
#include "order_book.hpp"
#include "samples.hpp"

#include <algorithm>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

template <typename F>
std::string thrown_message(F&& fn) {
    try {
        fn();
    } catch (const std::exception& ex) {
        return ex.what();
    }
    return {};
}

delivery::CityGraph shop_map() {
    return delivery::CityGraph::from_text(
        "2 1\n"
        "0 0 0 Depot\n"
        "1 1 0 Shop\n"
        "0 1 5\n");
}

delivery::CityGraph quarry_map() {
    return delivery::CityGraph::from_text(
        "3 1\n"
        "0 0 0 Depot\n"
        "1 1 0 Market\n"
        "2 3 1 Quarry\n"
        "0 1 4\n");
}

std::vector<int> log_ids(const delivery::OrderBook& book, delivery::LogKind kind) {
    std::vector<int> ids;
    for (const delivery::LogEntry& entry : book.log()) {
        if (entry.kind == kind) {
            ids.push_back(entry.tracking_id);
        }
    }
    return ids;
}

}  // namespace

TEST_CASE("tracking ids increase and the tree finds each order") {
    const delivery::CityGraph city = shop_map();
    delivery::OrderBook book(city, 0);
    book.set_time(5);

    const int first = book.accept("Ada Lovelace", "Bob", 2, 0, 1);
    const int second = book.accept("Cara", "Dan", 1, 3, 1);
    CHECK(first == 1);
    CHECK(second == 2);
    CHECK(book.order_count() == 2);
    CHECK(book.find(99) == nullptr);

    const delivery::Order* ada = book.find(1);
    REQUIRE(ada != nullptr);
    CHECK(ada->sender == "Ada Lovelace");
    CHECK(ada->recipient == "Bob");
    CHECK(ada->weight == 2);
    CHECK(ada->priority == 0);
    CHECK(ada->destination == 1);
    CHECK_FALSE(ada->express);
    CHECK(ada->state == delivery::PackageState::Pending);
    CHECK(std::string(delivery::state_name(ada->state)) == "Pending");
    CHECK(ada->created_at == 5);
    CHECK(ada->in_transit_at == delivery::kTimeUnset);
    CHECK(ada->delivered_at == delivery::kTimeUnset);
    CHECK(ada->arrival_number == 1);

    const delivery::Order* cara = book.find(2);
    REQUIRE(cara != nullptr);
    CHECK(cara->express);
    CHECK(cara->priority == 3);
    CHECK(book.normal_waiting() == 1);
    CHECK(book.express_waiting() == 1);
    CHECK(log_ids(book, delivery::LogKind::Accepted) == std::vector<int>{1, 2});
}

TEST_CASE("express is dispatched before normal orders") {
    const delivery::CityGraph city = shop_map();
    delivery::OrderBook book(city, 0);
    CHECK(book.accept("N1", "A", 1, 0, 1) == 1);
    CHECK(book.accept("E1", "B", 1, 1, 1) == 2);
    CHECK(book.accept("E2", "C", 1, 1, 1) == 3);
    CHECK(book.accept("N2", "D", 1, 0, 1) == 4);
    CHECK(book.accept("E3", "E", 1, 3, 1) == 5);

    // Priority 3, then the two priority-1 orders in arrival order, then FIFO.
    CHECK(book.take_next() == 5);
    CHECK(book.take_next() == 2);
    CHECK(book.take_next() == 3);
    CHECK(book.express_waiting() == 0);
    CHECK(book.take_next() == 1);
    CHECK(book.take_next() == 4);
    CHECK(book.normal_waiting() == 0);
    CHECK(book.order_count() == 5);
    CHECK(book.find(1)->state == delivery::PackageState::Pending);
    CHECK(log_ids(book, delivery::LogKind::Selected) == std::vector<int>{5, 2, 3, 1, 4});
    CHECK(thrown_message([&] { book.take_next(); }).find("waiting") != std::string::npos);
}

TEST_CASE("demo orders match the hand-worked dispatch order") {
    const delivery::CityGraph city = delivery::CityGraph::from_text(delivery::kDemoMap);
    delivery::OrderBook book(city, 0);
    book.load_text(delivery::kDemoOrders);

    // Ada 1 normal, Cara 2 express priority 2, Eve 3 normal,
    // Gina 4 express priority 5, Ivy 5 express priority 2.
    // Gina, then Cara before Ivy, then Ada before Eve.
    CHECK(book.order_count() == 5);
    CHECK(book.express_waiting() == 3);
    CHECK(book.normal_waiting() == 2);
    CHECK(book.find(4)->sender == "Gina");
    CHECK(book.find(4)->destination == 4);
    CHECK(book.find(2)->recipient == "Dan");

    CHECK(book.take_next() == 4);
    CHECK(book.take_next() == 2);
    CHECK(book.take_next() == 5);
    CHECK(book.take_next() == 1);
    CHECK(book.take_next() == 3);
}

TEST_CASE("unreachable and invalid orders are refused before an id is used") {
    const delivery::CityGraph quarry = quarry_map();
    delivery::OrderBook book(quarry, 0);
    CHECK(thrown_message([&] { book.accept("A", "B", 1, 0, 2); }).find("not reachable") !=
          std::string::npos);
    CHECK(book.order_count() == 0);
    CHECK(book.find(1) == nullptr);
    CHECK(book.accept("A", "B", 1, 0, 1) == 1);

    CHECK(thrown_message([&] { book.accept("", "B", 1, 0, 1); }).find("sender") != std::string::npos);
    CHECK(thrown_message([&] { book.accept("A", " ", 1, 0, 1); }).find("recipient") != std::string::npos);
    CHECK(thrown_message([&] { book.accept("A", "B", 0, 0, 1); }).find("weight") != std::string::npos);
    CHECK(thrown_message([&] { book.accept("A", "B", -3, 0, 1); }).find("weight") != std::string::npos);
    CHECK(thrown_message([&] { book.accept("A", "B", 1, -1, 1); }).find("priority") != std::string::npos);
    CHECK(thrown_message([&] { book.accept("A", "B", 1, 0, 9); }).find("not in the map") != std::string::npos);
    CHECK(book.order_count() == 1);
    CHECK(thrown_message([&] { book.set_time(-1); }).find("backwards") != std::string::npos);

    const std::string bad_batch = "Ada,Bob,1,0,1\nBad,,1,0,1\n";
    CHECK(thrown_message([&] { book.load_text(bad_batch); }).find("recipient") != std::string::npos);
    CHECK(book.order_count() == 1);
    CHECK(book.find(2) == nullptr);
    CHECK(thrown_message([&] { book.load_file("data/no_such_orders.txt"); }).find("Cannot open") !=
          std::string::npos);
    CHECK_THROWS_AS(delivery::OrderBook(quarry, 9), std::out_of_range);
}

TEST_CASE("closing the roads to a place makes a new order fail the reachability check") {
    delivery::CityGraph demo = delivery::CityGraph::from_text(delivery::kDemoMap);
    demo.set_road_open(8, 9, false);
    demo.set_road_open(4, 9, false);
    delivery::OrderBook book(demo, 0);
    CHECK(thrown_message([&] { book.accept("A", "B", 1, 0, 9); }).find("not reachable") !=
          std::string::npos);
    CHECK(book.order_count() == 0);
    const int id = book.accept("  Ada  ", " Bob ", 2, 0, 1);
    CHECK(id == 1);
    CHECK(book.find(id)->sender == "Ada");
    CHECK(book.find(id)->recipient == "Bob");
}

TEST_CASE("a mixed batch follows the heap and then the queue") {
    const delivery::CityGraph city = shop_map();
    delivery::OrderBook book(city, 0);
    struct Item {
        int id = 0;
        int priority = 0;
        int arrival = 0;
    };
    std::vector<Item> express;
    std::vector<int> normal;
    std::mt19937 rng(7);
    std::uniform_int_distribution<int> priority_roll(0, 4);
    std::uniform_int_distribution<int> weight_roll(1, 20);
    for (int i = 0; i < 40; ++i) {
        const int priority = priority_roll(rng);
        const int weight = weight_roll(rng);
        const int id = book.accept("S" + std::to_string(i), "R", weight, priority, 1);
        REQUIRE(book.find(id) != nullptr);
        CHECK(book.find(id)->weight == weight);
        if (priority > 0) {
            express.push_back(Item{id, priority, id});
        } else {
            normal.push_back(id);
        }
    }
    std::sort(express.begin(), express.end(), [](const Item& left, const Item& right) {
        if (left.priority != right.priority) {
            return left.priority > right.priority;
        }
        return left.arrival < right.arrival;
    });
    std::vector<int> expected;
    for (const Item& item : express) {
        expected.push_back(item.id);
    }
    for (int id : normal) {
        expected.push_back(id);
    }
    std::vector<int> got;
    while (book.express_waiting() + book.normal_waiting() > 0) {
        got.push_back(book.take_next());
    }
    CHECK(got == expected);
    CHECK(book.order_count() == 40);
}
