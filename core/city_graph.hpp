#pragma once

#include <iosfwd>
#include <string>
#include <vector>

namespace delivery {

// One intersection. id is also the index in the adjacency list, so lookups
// do not scan. The map file must use each id in 0..N-1 exactly once.
struct CityNode {
    int id = 0;
    double x = 0;
    double y = 0;
    std::string name;
};

// One direction of an undirected road. The opposite direction is a second
// Road with the same travel time and the same open flag.
struct Road {
    int to = 0;
    int travel_time = 0;
    bool open = true;
};

// Result of a shortest-path search. nodes is empty when found is false.
struct Route {
    bool found = false;
    long long distance = 0;
    std::vector<int> nodes;
};

// Distances and parents from one source to every node. An unreachable node
// has distance std::numeric_limits<long long>::max() and parent -1.
struct ShortestMap {
    std::vector<long long> distance;
    std::vector<int> parent;
};

// Weighted undirected city map. Roads the dispatcher has closed stay in the
// adjacency list and are skipped by every search.
class CityGraph {
public:
    static CityGraph from_file(const std::string& path);
    static CityGraph from_text(const std::string& text);

    // O(1).
    int node_count() const { return static_cast<int>(nodes_.size()); }

    // O(1). Counts each undirected road once.
    int road_count() const { return road_count_; }

    // O(1). Throws if id is not in the map.
    const CityNode& node(int id) const;

    // O(degree). Throws if id is not in the map.
    const std::vector<Road>& roads_from(int id) const;

    // O(degree). Throws if either id is missing or no such road exists.
    int road_time(int from, int to) const;

    // O(degree). False when the pair was never a road.
    bool has_road(int from, int to) const;

    // O(degree). Writes both directions. Throws if the road does not exist.
    void set_road_open(int from, int to, bool open);

    // O(V + E). True when target is source or an open-road walk exists.
    // Closed roads are not crossed.
    bool bfs_reachable(int source, int target) const;

    // O(V + E). One vector per connected component of open roads.
    // Each zone's ids are sorted, and zones are ordered by smallest id.
    // Iterative so a long street does not recurse down the call stack.
    std::vector<std::vector<int>> dfs_zones() const;

    // O((V + E) log (V + E)). Travel times are positive, so the first time a
    // node leaves the heap its distance is final. The heap has no decrease-key:
    // a better distance is pushed as a new entry, and a worse leftover is ignored.
    // Closed roads are not crossed. nodes runs from source to target.
    Route dijkstra(int source, int target) const;

    // O((V + E) log (V + E)). One search that fills every node, for callers
    // that need many targets from the same corner. Closed roads are skipped.
    ShortestMap dijkstra_from(int source) const;

private:
    static CityGraph load(std::istream& in);

    // stop_at >= 0 ends the search when that node is settled. -1 runs to completion.
    ShortestMap search_from(int source, int stop_at) const;

    void require_node(int id) const;
    int road_index(int from, int to) const;

    std::vector<CityNode> nodes_;
    std::vector<std::vector<Road>> adj_;
    int road_count_ = 0;
};

}  // namespace delivery
