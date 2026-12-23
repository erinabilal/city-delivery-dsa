#include "doctest.h"

#include "samples.hpp"
#include "simulation.hpp"


using namespace std;
// an order is created, carried, and delivered.
TEST_CASE("an order is created, carried, and delivered") {
    delivery::Simulation sim(delivery::CityGraph::from_text(delivery::kDemoMap), 0);
    sim.add_truck(10);
    sim.load_orders_text(delivery::kDemoOrders);
    CHECK(sim.orders().order_count() == 5);

    sim.dispatch();
    int guard = 0;
    while (guard < 10000) {
        bool moving = false;
        for (const delivery::TruckReport& report : sim.reports()) {
            if (report.on_road && !report.waiting) {
                moving = true;
            }
        }
        if (!moving && !sim.orders().has_waiting()) {
            break;
        }
        if (moving) {
            sim.step();
        } else {
            sim.dispatch();
        }
        ++guard;
    }

    int delivered = 0;
    for (int id = 1; id <= sim.orders().order_count(); ++id) {
        const delivery::Order* order = sim.orders().find(id);
        if (order != nullptr && order->state == delivery::PackageState::Delivered) {
            ++delivered;
        }
    }
    CHECK(delivered == 5);
    CHECK(sim.time() > 0);
    for (const delivery::TruckReport& report : sim.reports()) {
        CHECK_FALSE(report.on_road);
        CHECK(report.location == 0);
    }
}
