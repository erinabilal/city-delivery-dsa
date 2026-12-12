#pragma once

#include "city_graph.hpp"
#include "linked_list.hpp"
#include "order_book.hpp"
#include "stack.hpp"

#include <string>
#include <vector>

namespace delivery {

// One truck's planned trip. stops are the corners where it works, including
// the depot at both ends. packages_top_to_bottom is the cargo stack: the
// first id is the next package the truck can reach.
struct TruckReport {
    int id = 0;
    int capacity = 0;
    int location = 0;
    bool on_road = false;
    long long cost = 0;
    int load_weight = 0;
    // While the truck is between corners, location is the corner it left and
    // toward is the corner it is driving to. edge_left counts the minutes
    // still to spend on that road. toward is -1 when the truck is sitting still.
    int toward = -1;
    int edge_time = 0;
    int edge_left = 0;
    // True when the truck still has a route but no open road to the next stop.
    bool waiting = false;
    std::vector<int> stops;
    std::vector<int> path;
    std::vector<int> packages_top_to_bottom;
};

// Chosen before dispatch. 2-opt starts from the nearest-neighbour order and
// only keeps a change that shortens the trip. The depot stays at both ends.
enum class RouteMethod {
    NearestNeighbour,
    TwoOpt,
};

// One planned visit order. stops include the depot at both ends.
// milliseconds is the time spent ordering the stops, not the drive.
struct RouteQuote {
    long long cost = 0;
    double milliseconds = 0;
    std::vector<int> stops;
    std::vector<int> path;
};

// Both orders for the stops most recently given to a truck.
struct RouteComparison {
    bool ready = false;
    RouteQuote nearest;
    RouteQuote two_opt;
};

// Owns the city and the order book. Trucks start and finish at the depot.
// Copy and move are deleted: the book holds a pointer to this object's graph.
class Simulation {
public:
    Simulation(CityGraph city, int depot_id);

    Simulation(const Simulation&) = delete;
    Simulation& operator=(const Simulation&) = delete;
    Simulation(Simulation&&) = delete;
    Simulation& operator=(Simulation&&) = delete;

    // O(1).
    int time() const { return time_; }
    int depot_id() const { return book_.depot_id(); }

    const OrderBook& orders() const { return book_; }
    const CityGraph& city() const { return city_; }

    // Road edits made here do not reroute trucks. Live closures go through
    // set_road_open, which clears the distance cache and rebuilds routes.
    CityGraph& city() { return city_; }

    // O(1) amortized. Capacity must be positive. Ids start at 1.
    void add_truck(int capacity);
    int truck_count() const { return static_cast<int>(trucks_.size()); }

    // O(V + E). Rejects a package heavier than every truck before an id is used.
    int accept_order(const std::string& sender, const std::string& recipient, int weight,
                     int priority, int destination);

    // O(L * (V + E)) for L lines. A package heavier than every truck is refused
    // before any line from this batch is stored.
    void load_orders_text(const std::string& text);
    void load_orders_file(const std::string& path);

    // O(T log T + K^2 + (V + E) log (V + E)) for T idle trucks and K chosen
    // orders. Idle trucks are filled largest-capacity first. A truck stops
    // when the next waiting order does not fit; it does not skip that order.
    // A truck that has already left the depot can take one more order: it
    // returns to the depot, picks the package up, then delivers it.
    void dispatch();

    // O(1). Used by the next dispatch. The default is nearest neighbour.
    void set_route_method(RouteMethod method);
    RouteMethod route_method() const { return method_; }

    // O(1). Empty until a dispatch has ordered some stops.
    const RouteComparison& comparison() const { return comparison_; }

    // O(V + E + R) for the trucks whose remaining route is rebuilt.
    // Closes or reopens one undirected road, forgets cached paths, and
    // reroutes trucks. A truck already on that road finishes it first.
    void set_road_open(int from, int to, bool open);

    // O(T) plus the cost of starting a new leg. Advances every truck by one
    // time unit. An edge of travel time T takes T calls to finish.
    void step();

    // O(T + S + P) for stops and packages across the fleet.
    std::vector<TruckReport> reports() const;

    // O(V). How many source nodes have a stored shortest-path map.
    int cached_sources() const;

private:
    struct PlannedStop {
        int node = 0;
        bool deliver = false;
        bool pickup = false;
    };

    struct Truck {
        int id = 0;
        int capacity = 0;
        int load_weight = 0;
        int location = 0;
        bool on_road = false;
        bool left_depot = false;
        long long cost = 0;
        int next_stop = 0;
        int leg_at = 0;
        int time_left = 0;
        long long traveled = 0;
        bool waiting = false;
        bool hold_after_leg = false;
        bool waiting_at_end = false;
        LinkedList<PlannedStop> stops;
        Stack<int> packages;
        std::vector<int> leg;
        std::vector<int> planned_path;
    };

    struct CacheEntry {
        bool ready = false;
        std::vector<long long> distance;
        std::vector<int> parent;
    };

    const CacheEntry& routes_from(int source);
    std::vector<int> path_between(int from, int to);
    long long distance_between(int from, int to);
    void extend_path(std::vector<int>& path, const std::vector<int>& leg) const;

    void plan_route(Truck& truck, const std::vector<int>& ids);
    void append_order(Truck& truck, int id);
    void restore_pending(const std::vector<int>& ids);
    void push_under(Stack<int>& packages, int id) const;

    PlannedStop& stop_at(Truck& truck, int index);
    const PlannedStop& stop_at(const Truck& truck, int index) const;

    void drive(Truck& truck);
    void start_leg(Truck& truck);
    void arrive(Truck& truck);
    void clear_cache();
    bool reachable(int from, int to);
    void reroute(Truck& truck);
    std::vector<int> tour_path(const std::vector<int>& destinations);
    void activate_pickup(Truck& truck);
    void deliver_here(Truck& truck, int node);

    CityGraph city_;
    OrderBook book_;
    std::vector<Truck> trucks_;
    int time_ = 0;
    RouteMethod method_ = RouteMethod::NearestNeighbour;
    RouteComparison comparison_;
    std::vector<CacheEntry> cache_;
};

}  // namespace delivery
