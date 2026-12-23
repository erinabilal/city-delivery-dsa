#pragma once

#include "city_graph.hpp"
#include "linked_list.hpp"
#include "order_book.hpp"
#include "stack.hpp"

#include <string>
#include <vector>


using namespace std;
namespace delivery {

// one truck's planned trip. stops are the corners where it works, including
// the depot at both ends. packages_top_to_bottom is the cargo stack: the
// first id is the next package the truck can reach.
struct TruckReport {
    int id = 0;
    int capacity = 0;
    int location = 0;
    bool on_road = false;
    long long cost = 0;
    int load_weight = 0;
    // while the truck is between corners, location is the corner it left and
    // toward is the corner it is driving to. edge_left counts the minutes
    // still to spend on that road. toward is -1 when the truck is sitting still.
    int toward = -1;
    int edge_time = 0;
    int edge_left = 0;
    // true when the truck still has a route but no open road to the next stop.
    bool waiting = false;
    vector<int> stops;
    vector<int> path;
    vector<int> packages_top_to_bottom;
};

// chosen before dispatch. 2-opt starts from the nearest-neighbour order and
// only keeps a change that shortens the trip. the depot stays at both ends.
enum class RouteMethod {
    NearestNeighbour,
    TwoOpt,
};

// one planned visit order. stops include the depot at both ends.
// milliseconds is the time spent ordering the stops, not the drive.
struct RouteQuote {
    long long cost = 0;
    double milliseconds = 0;
    vector<int> stops;
    vector<int> path;
};

// both orders for the stops most recently given to a truck.
struct RouteComparison {
    bool ready = false;
    RouteQuote nearest;
    RouteQuote two_opt;
};

// owns the city and the order book. trucks start and finish at the depot.
// copy and move are deleted: the book holds a pointer to this object's graph.
class Simulation {
public:
    // take ownership of the city and open an order book on it.
    Simulation(CityGraph city, int depot_id);

    // no copying. the book points at this simulation's graph.
    Simulation(const Simulation&) = delete;
    // no copy assignment.
    Simulation& operator=(const Simulation&) = delete;
    // no moving either.
    Simulation(Simulation&&) = delete;
    // no move assignment.
    Simulation& operator=(Simulation&&) = delete;

    // current clock.
    int time() const { return time_; }
    // depot corner id.
    int depot_id() const { return book_.depot_id(); }

    // read-only view of the order book.
    const OrderBook& orders() const { return book_; }
    // read-only view of the city.
    const CityGraph& city() const { return city_; }

    // road edits made here don't reroute trucks. live closures go through
    // set_road_open, which clears the distance cache and rebuilds routes.
    CityGraph& city() { return city_; }

    // add a truck. capacity must be positive. ids start at 1.
    void add_truck(int capacity);
    // how many trucks have been added.
    int truck_count() const { return static_cast<int>(trucks_.size()); }

    // accept an order. rejects a package heavier than every truck before an id is used.
    int accept_order(const string& sender, const string& recipient, int weight,
                     int priority, int destination);

    // load a batch of orders. a package heavier than every truck is refused
    // before any line from this batch is stored.
    void load_orders_text(const string& text);
    // read an order file and load it.
    void load_orders_file(const string& path);

    // send idle trucks out. idle trucks are filled largest-capacity first.
    // a truck stops when the next waiting order doesn't fit. it doesn't skip that order.
    // it leaves that order for another truck.
    // a truck that has already left the depot can take one more order: it
    // returns to the depot, picks the package up, then delivers it.
    void dispatch();

    // pick nearest neighbour or 2-opt for the next dispatch.
    void set_route_method(RouteMethod method);
    // which route method the next dispatch will use.
    RouteMethod route_method() const { return method_; }

    // the last nearest-neighbour vs 2-opt comparison. empty until a dispatch has run.
    const RouteComparison& comparison() const { return comparison_; }

    // close or reopen one road, forget cached paths, and reroute trucks.
    // a truck already on that road finishes it first.
    // then the rest of the trip is rebuilt.
    void set_road_open(int from, int to, bool open);

    // move every truck forward by one minute.
    // a road of travel time t takes t calls to finish.
    void step();

    // snapshot of every truck, for the gui and the console.
    vector<TruckReport> reports() const;

    // how many corners currently have a stored shortest-path map.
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
        vector<int> leg;
        vector<int> planned_path;
    };

    struct CacheEntry {
        bool ready = false;
        vector<long long> distance;
        vector<int> parent;
    };

    // shortest-path cache for one source corner.
    const CacheEntry& routes_from(int source);
    // corner-by-corner path between two places.
    vector<int> path_between(int from, int to);
    // cached travel time between two places.
    long long distance_between(int from, int to);
    // glue the next leg onto the path, without repeating the shared corner.
    void extend_path(vector<int>& path, const vector<int>& leg) const;

    // group orders by destination, order the stops, and load the cargo stack.
    void plan_route(Truck& truck, const vector<int>& ids);
    // add one more pickup to a truck that is already out.
    void append_order(Truck& truck, int id);
    // put a batch of orders back if the route can't be built.
    void restore_pending(const vector<int>& ids);
    // hide a new package under the current cargo.
    void push_under(Stack<int>& packages, int id) const;

    // walk the stop list to one index.
    PlannedStop& stop_at(Truck& truck, int index);
    // same stop lookup, when the truck is const.
    const PlannedStop& stop_at(const Truck& truck, int index) const;

    // advance one truck by a minute, or start the next leg.
    void drive(Truck& truck);
    // leave the current corner toward the next stop.
    void start_leg(Truck& truck);
    // reach the next corner and do the pickup or delivery.
    void arrive(Truck& truck);
    // forget stored shortest paths after a road changes.
    void clear_cache();
    // can this truck still get from here to there?
    bool reachable(int from, int to);
    // rebuild a truck's remaining trip after a closure.
    void reroute(Truck& truck);
    // turn a stop order into the actual road path.
    vector<int> tour_path(const vector<int>& destinations);
    // send the truck back to the depot for one extra package.
    void activate_pickup(Truck& truck);
    // unload every package meant for this corner.
    void deliver_here(Truck& truck, int node);

    CityGraph city_;
    OrderBook book_;
    vector<Truck> trucks_;
    int time_ = 0;
    RouteMethod method_ = RouteMethod::NearestNeighbour;
    RouteComparison comparison_;
    vector<CacheEntry> cache_;
};

}  // namespace delivery
