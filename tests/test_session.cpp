#include "demo_map_path.hpp"
#include "session.hpp"

#include "doctest.h"

#include <fstream>
#include <sstream>
#include <string>

namespace {

std::string read_text(const char* path) {
    std::ifstream input(path);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

}  // namespace

TEST_CASE("the web session loads the demo and keeps the city when a later call fails") {
    delivery::WebSession session;
    CHECK(session.snapshot().find("\"ready\":false") != std::string::npos);
    CHECK(session.dispatch().find("Load a map first.") != std::string::npos);

    const std::string loaded = session.load_demo(read_text(kDemoMapPath), read_text(kDemoOrdersPath), 10);
    CHECK(loaded.find("\"ok\":true") != std::string::npos);
    CHECK(loaded.find("\"ready\":true") != std::string::npos);
    CHECK(loaded.find("Depot") != std::string::npos);
    CHECK(loaded.find("\"waitingExpress\":3") != std::string::npos);
    CHECK(loaded.find("\"waitingNormal\":2") != std::string::npos);
    CHECK(loaded.find("\"state\":\"Pending\"") != std::string::npos);

    const std::string bad = session.load_demo("this is not a map", "", 10);
    CHECK(bad.find("\"ok\":false") != std::string::npos);
    CHECK(session.snapshot().find("Depot") != std::string::npos);

    const std::string quoted = session.add_order("A\"da", "Bob", 1, 0, 1);
    CHECK(quoted.find("A\\\"da") != std::string::npos);

    const std::string too_heavy = session.add_order("Ada", "Bob", 50, 0, 1);
    CHECK(too_heavy.find("\"ok\":false") != std::string::npos);
    CHECK(session.snapshot().find("A\\\"da") != std::string::npos);
}

TEST_CASE("dispatch, one step, and reset come back as JSON") {
    delivery::WebSession session;
    CHECK(session.load_demo(read_text(kDemoMapPath), "", 10).find("\"ready\":true") != std::string::npos);
    CHECK(session.add_order("Ada", "Bob", 1, 0, 1).find("\"id\":1") != std::string::npos);

    const std::string sent = session.dispatch();
    CHECK(sent.find("\"onRoad\":true") != std::string::npos);

    const std::string moved = session.step();
    CHECK(moved.find("\"toward\":1") != std::string::npos);
    CHECK(moved.find("\"edgeTime\":4") != std::string::npos);
    CHECK(moved.find("\"edgeLeft\":3") != std::string::npos);

    const std::string fresh = session.reset();
    CHECK(fresh.find("\"time\":0") != std::string::npos);
    CHECK(fresh.find("\"onRoad\":false") != std::string::npos);
    CHECK(fresh.find("\"orders\":[]") != std::string::npos);
}

TEST_CASE("a generated city and an extra truck appear in the snapshot") {
    delivery::WebSession session;
    const std::string city = session.generate(7, 50, 4, 10);
    CHECK(city.find("\"ready\":true") != std::string::npos);
    CHECK(city.find("Corner 1") != std::string::npos);
    CHECK(city.find("\"id\":1") != std::string::npos);

    const std::string two = session.add_truck(8);
    CHECK(two.find("\"id\":2,\"capacity\":8") != std::string::npos);

    const std::string again = session.reset();
    CHECK(again.find("\"id\":2,\"capacity\":8") == std::string::npos);
    CHECK(again.find("Corner 1") != std::string::npos);
}

TEST_CASE("the page can choose a route method and close a road") {
    delivery::WebSession session;
    CHECK(session.set_method(1).find("Load a map first.") != std::string::npos);
    CHECK(session.load_demo(read_text(kDemoMapPath), "", 10).find("\"method\":0") != std::string::npos);

    const std::string chosen = session.set_method(1);
    CHECK(chosen.find("\"ok\":true") != std::string::npos);
    CHECK(chosen.find("\"method\":1") != std::string::npos);
    CHECK(session.set_method(3).find("\"ok\":false") != std::string::npos);
    CHECK(session.snapshot().find("\"method\":1") != std::string::npos);

    CHECK(session.add_order("Ada", "Bob", 1, 0, 1).find("\"id\":1") != std::string::npos);
    const std::string sent = session.dispatch();
    CHECK(sent.find("\"comparison\":{\"ready\":true") != std::string::npos);
    CHECK(sent.find("\"twoOpt\"") != std::string::npos);

    const std::string closed = session.set_road(0, 1, false);
    CHECK(closed.find("\"from\":0,\"to\":1,\"time\":4,\"open\":false") != std::string::npos);
    CHECK(closed.find("\"waiting\"") != std::string::npos);

    const std::string missing = session.set_road(0, 99, false);
    CHECK(missing.find("\"ok\":false") != std::string::npos);
    CHECK(session.snapshot().find("\"open\":false") != std::string::npos);
}
