#pragma once

#include <string>


using namespace std;
namespace delivery {

// pending until a truck is loaded, then in transit, then delivered.
// delayed means the package is on a truck but its stop can't be reached
// in the current stop order. "in transit" is two words so a table can show
// the state without a legend.
enum class PackageState {
    Pending,
    InTransit,
    Delivered,
    Delayed,
};

inline constexpr int kTimeUnset = -1;

// turn a package state into the words shown in the table.
inline const char* state_name(PackageState state) {
    switch (state) {
    case PackageState::Pending:
        return "Pending";
    case PackageState::InTransit:
        return "In Transit";
    case PackageState::Delivered:
        return "Delivered";
    case PackageState::Delayed:
        return "Delayed";
    }
    return "Unknown";
}

// one package. tracking_id and arrival_number are the same sequence: the book
// assigns the next integer when the order is accepted, and that integer is
// also the arrival number used to break express-priority ties.
struct Order {
    int tracking_id = 0;
    int arrival_number = 0;
    string sender;
    string recipient;
    int weight = 0;
    int priority = 0;
    int destination = 0;
    bool express = false;
    PackageState state = PackageState::Pending;
    int created_at = 0;
    int in_transit_at = kTimeUnset;
    int delivered_at = kTimeUnset;
};

enum class LogKind {
    Accepted,
    Selected,
    InTransit,
    Delivered,
    Delayed,
    Rerouted,
};

// one line of the delivery log. the book stores these in a linked list.
struct LogEntry {
    int time = 0;
    int tracking_id = 0;
    LogKind kind = LogKind::Accepted;
    string note;
};

}  // namespace delivery
