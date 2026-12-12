#include "city_graph.hpp"

#include "binary_heap.hpp"
#include "queue.hpp"
#include "stack.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace delivery {
namespace {

// A bad header must fail before it tries to allocate a huge adjacency list.
constexpr int kMaxNodes = 1000000;
constexpr int kMaxRoads = 5000000;

[[noreturn]] void fail(int line, const std::string& message) {
    throw std::runtime_error("Map line " + std::to_string(line) + ": " + message);
}

void trim(std::string& text) {
    std::size_t begin = 0;
    while (begin < text.size() &&
           std::isspace(static_cast<unsigned char>(text[begin])) != 0) {
        ++begin;
    }
    std::size_t end = text.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(text[end - 1])) != 0) {
        --end;
    }
    text = text.substr(begin, end - begin);
}

// The whole token has to be a number. "12abc" and "1.5" are not integers.
bool parse_i32(const std::string& token, int& out) {
    if (token.empty()) {
        return false;
    }
    try {
        std::size_t used = 0;
        const long long value = std::stoll(token, &used, 10);
        if (used != token.size()) {
            return false;
        }
        if (value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
            return false;
        }
        out = static_cast<int>(value);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

bool parse_coord(const std::string& token, double& out) {
    if (token.empty()) {
        return false;
    }
    try {
        std::size_t used = 0;
        const double value = std::stod(token, &used);
        if (used != token.size() || !std::isfinite(value)) {
            return false;
        }
        out = value;
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

struct ReadLine {
    bool ok = false;
    int number = 0;
    std::string text;
};

ReadLine next_line(std::istream& in, int& line_no) {
    ReadLine line;
    line.ok = static_cast<bool>(std::getline(in, line.text));
    if (!line.ok) {
        return line;
    }
    ++line_no;
    line.number = line_no;
    if (!line.text.empty() && line.text.back() == '\r') {
        line.text.pop_back();
    }
    return line;
}

// Farther entries rank below closer ones, so the heap top is the next node
// Dijkstra should settle. Equal distances break ties by smaller id.
struct SearchNode {
    long long distance = 0;
    int id = 0;
};

struct ClosestFirst {
    bool operator()(const SearchNode& left, const SearchNode& right) const {
        if (left.distance != right.distance) {
            return left.distance > right.distance;
        }
        return left.id > right.id;
    }
};

}  // namespace

CityGraph CityGraph::from_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Cannot open map file: " + path);
    }
    return load(in);
}

CityGraph CityGraph::from_text(const std::string& text) {
    std::istringstream in(text);
    return load(in);
}

CityGraph CityGraph::load(std::istream& in) {
    int line_no = 0;
    const ReadLine header = next_line(in, line_no);
    if (!header.ok) {
        throw std::runtime_error("Map is empty");
    }

    std::istringstream header_stream(header.text);
    std::string n_tok;
    std::string m_tok;
    if (!(header_stream >> n_tok >> m_tok)) {
        fail(header.number, "expected N and M");
    }
    std::string extra;
    if (header_stream >> extra) {
        fail(header.number, "too many fields");
    }

    int node_count = 0;
    int road_count = 0;
    if (!parse_i32(n_tok, node_count) || !parse_i32(m_tok, road_count)) {
        fail(header.number, "N and M must be integers");
    }
    if (node_count < 0 || road_count < 0) {
        fail(header.number, "N and M must be zero or positive");
    }
    if (node_count > kMaxNodes) {
        fail(header.number, "N is too large");
    }
    if (road_count > kMaxRoads) {
        fail(header.number, "M is too large");
    }

    CityGraph graph;
    graph.nodes_.resize(static_cast<std::size_t>(node_count));
    graph.adj_.resize(static_cast<std::size_t>(node_count));
    std::vector<char> seen(static_cast<std::size_t>(node_count), 0);

    for (int i = 0; i < node_count; ++i) {
        const ReadLine line = next_line(in, line_no);
        if (!line.ok) {
            fail(line_no + 1, "unexpected end of map while reading nodes");
        }
        std::istringstream row(line.text);
        std::string id_tok;
        std::string x_tok;
        std::string y_tok;
        if (!(row >> id_tok >> x_tok >> y_tok)) {
            fail(line.number, "expected id, x, y, and name");
        }
        int id = 0;
        double x = 0;
        double y = 0;
        if (!parse_i32(id_tok, id)) {
            fail(line.number, "node id must be an integer");
        }
        if (id < 0 || id >= node_count) {
            fail(line.number, "node id " + std::to_string(id) + " is outside 0.." +
                                  std::to_string(node_count - 1));
        }
        if (seen[static_cast<std::size_t>(id)] != 0) {
            fail(line.number, "duplicate node id " + std::to_string(id));
        }
        if (!parse_coord(x_tok, x) || !parse_coord(y_tok, y)) {
            fail(line.number, "x and y must be finite numbers");
        }
        std::string name;
        std::getline(row, name);
        trim(name);
        if (name.empty()) {
            fail(line.number, "node name is empty");
        }
        seen[static_cast<std::size_t>(id)] = 1;
        CityNode& node = graph.nodes_[static_cast<std::size_t>(id)];
        node.id = id;
        node.x = x;
        node.y = y;
        node.name = std::move(name);
    }

    for (int id = 0; id < node_count; ++id) {
        if (seen[static_cast<std::size_t>(id)] == 0) {
            throw std::runtime_error("Map is missing node id " + std::to_string(id));
        }
    }

    for (int i = 0; i < road_count; ++i) {
        const ReadLine line = next_line(in, line_no);
        if (!line.ok) {
            fail(line_no + 1, "unexpected end of map while reading roads");
        }
        std::istringstream row(line.text);
        std::string u_tok;
        std::string v_tok;
        std::string time_tok;
        if (!(row >> u_tok >> v_tok >> time_tok)) {
            fail(line.number, "expected u, v, and time");
        }
        if (row >> extra) {
            fail(line.number, "too many fields");
        }
        int u = 0;
        int v = 0;
        int travel_time = 0;
        if (!parse_i32(u_tok, u) || !parse_i32(v_tok, v) || !parse_i32(time_tok, travel_time)) {
            fail(line.number, "u, v, and time must be integers");
        }
        if (u < 0 || u >= node_count || v < 0 || v >= node_count) {
            fail(line.number, "road endpoint is outside 0.." + std::to_string(node_count - 1));
        }
        if (u == v) {
            fail(line.number, "road from " + std::to_string(u) + " to itself is not allowed");
        }
        if (travel_time <= 0) {
            fail(line.number, "travel time must be positive");
        }
        if (graph.road_index(u, v) >= 0) {
            fail(line.number, "road between " + std::to_string(u) + " and " + std::to_string(v) +
                                  " is listed twice");
        }
        graph.adj_[static_cast<std::size_t>(u)].push_back(Road{v, travel_time, true});
        graph.adj_[static_cast<std::size_t>(v)].push_back(Road{u, travel_time, true});
        ++graph.road_count_;
    }

    while (true) {
        const ReadLine line = next_line(in, line_no);
        if (!line.ok) {
            break;
        }
        std::string leftover = line.text;
        trim(leftover);
        if (!leftover.empty()) {
            fail(line.number, "extra data after the map");
        }
    }
    return graph;
}

void CityGraph::require_node(int id) const {
    if (id < 0 || id >= node_count()) {
        throw std::out_of_range("Node id " + std::to_string(id) + " is not in the map");
    }
}

int CityGraph::road_index(int from, int to) const {
    const std::vector<Road>& roads = adj_[static_cast<std::size_t>(from)];
    for (std::size_t i = 0; i < roads.size(); ++i) {
        if (roads[i].to == to) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const CityNode& CityGraph::node(int id) const {
    require_node(id);
    return nodes_[static_cast<std::size_t>(id)];
}

const std::vector<Road>& CityGraph::roads_from(int id) const {
    require_node(id);
    return adj_[static_cast<std::size_t>(id)];
}

int CityGraph::road_time(int from, int to) const {
    require_node(from);
    require_node(to);
    const int index = road_index(from, to);
    if (index < 0) {
        throw std::runtime_error("No road between " + std::to_string(from) + " and " +
                                 std::to_string(to));
    }
    return adj_[static_cast<std::size_t>(from)][static_cast<std::size_t>(index)].travel_time;
}

bool CityGraph::has_road(int from, int to) const {
    require_node(from);
    require_node(to);
    return road_index(from, to) >= 0;
}

void CityGraph::set_road_open(int from, int to, bool open) {
    require_node(from);
    require_node(to);
    const int forward = road_index(from, to);
    const int backward = road_index(to, from);
    if (forward < 0 || backward < 0) {
        throw std::runtime_error("No road between " + std::to_string(from) + " and " +
                                 std::to_string(to));
    }
    adj_[static_cast<std::size_t>(from)][static_cast<std::size_t>(forward)].open = open;
    adj_[static_cast<std::size_t>(to)][static_cast<std::size_t>(backward)].open = open;
}

bool CityGraph::bfs_reachable(int source, int target) const {
    require_node(source);
    require_node(target);
    if (source == target) {
        return true;
    }

    std::vector<char> seen(static_cast<std::size_t>(node_count()), 0);
    Queue<int> waiting;
    waiting.push(source);
    seen[static_cast<std::size_t>(source)] = 1;

    while (!waiting.empty()) {
        const int current = waiting.pop();
        for (const Road& road : adj_[static_cast<std::size_t>(current)]) {
            if (!road.open || seen[static_cast<std::size_t>(road.to)] != 0) {
                continue;
            }
            if (road.to == target) {
                return true;
            }
            seen[static_cast<std::size_t>(road.to)] = 1;
            waiting.push(road.to);
        }
    }
    return false;
}

std::vector<std::vector<int>> CityGraph::dfs_zones() const {
    std::vector<char> seen(static_cast<std::size_t>(node_count()), 0);
    std::vector<std::vector<int>> zones;

    for (int start = 0; start < node_count(); ++start) {
        if (seen[static_cast<std::size_t>(start)] != 0) {
            continue;
        }
        std::vector<int> zone;
        Stack<int> pending;
        pending.push(start);
        seen[static_cast<std::size_t>(start)] = 1;
        while (!pending.empty()) {
            const int current = pending.pop();
            zone.push_back(current);
            for (const Road& road : adj_[static_cast<std::size_t>(current)]) {
                if (!road.open || seen[static_cast<std::size_t>(road.to)] != 0) {
                    continue;
                }
                seen[static_cast<std::size_t>(road.to)] = 1;
                pending.push(road.to);
            }
        }
        std::sort(zone.begin(), zone.end());
        zones.push_back(std::move(zone));
    }
    return zones;
}

ShortestMap CityGraph::search_from(int source, int stop_at) const {
    const long long inf = std::numeric_limits<long long>::max();
    ShortestMap map;
    map.distance.assign(static_cast<std::size_t>(node_count()), inf);
    map.parent.assign(static_cast<std::size_t>(node_count()), -1);
    map.distance[static_cast<std::size_t>(source)] = 0;

    BinaryHeap<SearchNode, ClosestFirst> heap;
    heap.push(SearchNode{0, source});

    while (!heap.empty()) {
        const SearchNode current = heap.pop();
        if (current.distance != map.distance[static_cast<std::size_t>(current.id)]) {
            continue;
        }
        if (stop_at >= 0 && current.id == stop_at) {
            break;
        }
        for (const Road& road : adj_[static_cast<std::size_t>(current.id)]) {
            if (!road.open) {
                continue;
            }
            if (current.distance > inf - road.travel_time) {
                throw std::runtime_error("Shortest path distance does not fit in a 64-bit integer");
            }
            const long long next = current.distance + road.travel_time;
            if (next < map.distance[static_cast<std::size_t>(road.to)]) {
                map.distance[static_cast<std::size_t>(road.to)] = next;
                map.parent[static_cast<std::size_t>(road.to)] = current.id;
                heap.push(SearchNode{next, road.to});
            }
        }
    }
    return map;
}

ShortestMap CityGraph::dijkstra_from(int source) const {
    require_node(source);
    return search_from(source, -1);
}

Route CityGraph::dijkstra(int source, int target) const {
    require_node(source);
    require_node(target);

    Route same;
    if (source == target) {
        same.found = true;
        same.distance = 0;
        same.nodes.push_back(source);
        return same;
    }

    const ShortestMap map = search_from(source, target);
    const long long inf = std::numeric_limits<long long>::max();
    if (map.distance[static_cast<std::size_t>(target)] == inf) {
        return Route{};
    }

    Route route;
    route.found = true;
    route.distance = map.distance[static_cast<std::size_t>(target)];
    for (int at = target; at != -1; at = map.parent[static_cast<std::size_t>(at)]) {
        route.nodes.push_back(at);
        if (at == source) {
            break;
        }
    }
    std::reverse(route.nodes.begin(), route.nodes.end());
    if (route.nodes.empty() || route.nodes.front() != source) {
        throw std::logic_error("Shortest path did not reach the source");
    }
    return route;
}

}  // namespace delivery
