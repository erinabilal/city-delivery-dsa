#pragma once

#include "avl_tree.hpp"
#include "binary_heap.hpp"
#include "linked_list.hpp"
#include "order.hpp"
#include "queue.hpp"

#include <string>

namespace delivery {

class CityGraph;

// Holds every accepted order and the two waiting lines.
// Priority 0 is a normal order and waits in a FIFO queue.
// Priority 1 and above is express and waits in a heap: higher priority first,
// and the same priority keeps the earlier arrival number first.
// Express is always taken before any normal order.
// The CityGraph passed in must outlive this book. Reachability is checked
// against that graph at the moment of acceptance.
class OrderBook {
public:
    OrderBook(const CityGraph& city, int depot_id);

    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;

    // O(1).
    int time() const { return time_; }

    // O(1). Rejects a clock that moves backwards so the log stays in order.
    void set_time(int time);

    // O(1).
    int depot_id() const { return depot_id_; }

    // O(V + E). BFS confirms the destination is reachable from the depot,
    // then the order is stored. Tracking ids start at 1.
    int accept(const std::string& sender, const std::string& recipient, int weight, int priority,
               int destination);

    // O(L * (V + E)) for L lines. A bad line inserts nothing from this batch.
    // Blank lines are ignored. Each other line is
    // sender,recipient,weight,priority,destination.
    void load_text(const std::string& text);
    void load_file(const std::string& path);

    // O(log n). Null when the id was never accepted.
    const Order* find(int tracking_id) const;

    // O(1) to see which line is next, then O(log n) to read the order.
    // Null when nothing is waiting. Does not remove the order.
    bool has_waiting() const;
    const Order* peek_next() const;

    // O(log n). Pending becomes In Transit, In Transit or Delayed becomes
    // Delivered, and In Transit becomes Delayed when a closure moves the stop.
    void mark_in_transit(int tracking_id, int time);
    void mark_delivered(int tracking_id, int time);
    void mark_delayed(int tracking_id);

    // O(n) for a normal order, O(log n) for an express one.
    // Takes a package off a truck and puts it back on its waiting line.
    void return_pending(int tracking_id);

    // O(1). One log line. Used for a reroute, which names the old and new cost.
    void log_event(int tracking_id, LogKind kind, const std::string& note);

    // O(log n) for an express order, O(1) for a normal one.
    // Removes it from the waiting line. The order stays Pending in the tree
    // until a later step puts it on a truck.
    int take_next();

    // O(n) for a normal order, O(log n) for an express one.
    // Puts a pending order back at the front of its waiting line. A route
    // that cannot be built uses this so the order is not dropped.
    void requeue(int tracking_id);

    // O(1).
    int order_count() const { return static_cast<int>(orders_.size()); }
    int express_waiting() const { return static_cast<int>(express_.size()); }
    int normal_waiting() const { return static_cast<int>(normal_.size()); }

    // O(1). The list is oldest entry first.
    const LinkedList<LogEntry>& log() const { return log_; }

private:
    struct Fields {
        std::string sender;
        std::string recipient;
        int weight = 0;
        int priority = 0;
        int destination = 0;
    };

    // Lower priority ranks below. Same priority: a later arrival ranks below.
    struct ExpressKey {
        int priority = 0;
        int arrival_number = 0;
        int tracking_id = 0;
    };

    struct ExpressRank {
        bool operator()(const ExpressKey& left, const ExpressKey& right) const {
            if (left.priority != right.priority) {
                return left.priority < right.priority;
            }
            if (left.arrival_number != right.arrival_number) {
                return left.arrival_number > right.arrival_number;
            }
            return left.tracking_id > right.tracking_id;
        }
    };

    Fields validate(const std::string& sender, const std::string& recipient, int weight, int priority,
                    int destination, int line) const;
    Fields parse_line(const std::string& line, int line_number) const;
    int insert(const Fields& fields);
    void append_log(int tracking_id, LogKind kind, const std::string& note);

    const CityGraph* city_ = nullptr;
    int depot_id_ = 0;
    int time_ = 0;
    int next_id_ = 1;
    AVLTree<int, Order> orders_;
    BinaryHeap<ExpressKey, ExpressRank> express_;
    Queue<int> normal_;
    LinkedList<LogEntry> log_;
};

}  // namespace delivery
