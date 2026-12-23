#pragma once

#include "avl_tree.hpp"
#include "binary_heap.hpp"
#include "linked_list.hpp"
#include "order.hpp"
#include "queue.hpp"

#include <string>


using namespace std;
namespace delivery {

class CityGraph;

// holds every accepted order and the two waiting lines.
// priority 0 is a normal order and waits in a fifo queue.
// priority 1 and above is express and waits in a heap: higher priority first,
// and the same priority keeps the earlier arrival number first.
// express is always taken before any normal order.
// the city graph passed in must outlive this book. reachability is checked
// against that graph when the order is accepted.
class OrderBook {
public:
    // start an empty book that checks reachability on this city.
    OrderBook(const CityGraph& city, int depot_id);

    // no copying. the book borrows the city pointer.
    OrderBook(const OrderBook&) = delete;
    // no copy assignment either.
    OrderBook& operator=(const OrderBook&) = delete;

    // current simulation clock.
    int time() const { return time_; }

    // set the clock. rejects a time that moves backwards so the log stays in order.
    void set_time(int time);

    // which corner is the depot.
    int depot_id() const { return depot_id_; }

    // accept an order after bfs says the destination is reachable from the depot.
    // then the order is stored. tracking ids start at 1.
    int accept(const string& sender, const string& recipient, int weight, int priority,
               int destination);

    // load a whole batch. a bad line inserts nothing from this batch.
    // blank lines are ignored. each other line is
    // sender,recipient,weight,priority,destination.
    void load_text(const string& text);
    // read an order file and load its text.
    void load_file(const string& path);

    // find an order by tracking id. null if it was never accepted.
    const Order* find(int tracking_id) const;

    // true if anything is waiting. peek looks at the next order without removing it.
    // null when nothing is waiting. doesn't remove the order.
    bool has_waiting() const;
    // next order to dispatch. express first, otherwise the front of the normal queue.
    const Order* peek_next() const;

    // update package state. pending becomes in transit, in transit or delayed becomes
    // delivered, and in transit becomes delayed when a closure moves the stop.
    void mark_in_transit(int tracking_id, int time);
    // package made it to the recipient.
    void mark_delivered(int tracking_id, int time);
    // package is still on the truck, but the stop got cut off.
    void mark_delayed(int tracking_id);

    // take a package off a truck and put it back on its waiting line.
    void return_pending(int tracking_id);

    // write one log line. used for a reroute, which names the old and new cost.
    void log_event(int tracking_id, LogKind kind, const string& note);

    // take the next waiting order. express comes off the heap, normal comes off the queue.
    // removes it from the waiting line. the order stays pending in the tree
    // until a later step puts it on a truck.
    int take_next();

    // put an order back on its waiting line.
    // puts a pending order back at the front of its waiting line. a route
    // that can't be built uses this so the order is not dropped.
    void requeue(int tracking_id);

    // how many orders have been accepted.
    int order_count() const { return static_cast<int>(orders_.size()); }
    // how many express orders are still waiting.
    int express_waiting() const { return static_cast<int>(express_.size()); }
    // how many normal orders are still waiting.
    int normal_waiting() const { return static_cast<int>(normal_.size()); }

    // the delivery log, oldest entry first.
    const LinkedList<LogEntry>& log() const { return log_; }

private:
    struct Fields {
        string sender;
        string recipient;
        int weight = 0;
        int priority = 0;
        int destination = 0;
    };

    // lower priority ranks below. same priority: a later arrival ranks below.
    struct ExpressKey {
        int priority = 0;
        int arrival_number = 0;
        int tracking_id = 0;
    };

    struct ExpressRank {
        // higher priority wins. same priority, earlier arrival wins.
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

    // check one order and reject anything the city can't serve.
    Fields validate(const string& sender, const string& recipient, int weight, int priority,
                    int destination, int line) const;
    // split one csv line into order fields.
    Fields parse_line(const string& line, int line_number) const;
    // store a checked order in the avl tree and on its waiting line.
    int insert(const Fields& fields);
    // push one log line onto the linked list.
    void append_log(int tracking_id, LogKind kind, const string& note);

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
