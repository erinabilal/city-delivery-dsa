#pragma once

#include <iosfwd>
#include <string>
#include <vector>


using namespace std;
namespace delivery {

// one intersection. id is also the index in the adjacency list, so lookups
// don't scan. the map file must use each id in 0..n-1 exactly once.
struct CityNode {
    int id = 0;
    double x = 0;
    double y = 0;
    string name;
};

// one direction of an undirected road. the opposite direction is a second
// road with the same travel time and the same open flag.
struct Road {
    int to = 0;
    int travel_time = 0;
    bool open = true;
};

// result of a shortest-path search. nodes is empty when found is false.
struct Route {
    bool found = false;
    long long distance = 0;
    vector<int> nodes;
};

// distances and parents from one source to every node. an unreachable node
// has distance numeric_limits<long long>::max() and parent -1.
struct ShortestMap {
    vector<long long> distance;
    vector<int> parent;
};

// weighted undirected city map. roads the dispatcher has closed stay in the
// adjacency list and get skipped by every search.
class CityGraph {
public:
    // load a map from a file.
    static CityGraph from_file(const string& path);
    // load a map from a string.
    static CityGraph from_text(const string& text);

    // how many corners the map has.
    int node_count() const { return static_cast<int>(nodes_.size()); }

    // how many undirected roads there are. each road is counted once.
    int road_count() const { return road_count_; }

    // look up one corner. blows up if that id isn't in the map.
    const CityNode& node(int id) const;

    // roads leaving this corner. blows up if that id isn't in the map.
    const vector<Road>& roads_from(int id) const;

    // travel time of one road. blows up if either id or the road is missing.
    int road_time(int from, int to) const;

    // true if those two corners share a road, even if it's closed.
    bool has_road(int from, int to) const;

    // open or close a road in both directions. blows up if the road doesn't exist.
    void set_road_open(int from, int to, bool open);

    // bfs. true if you can walk from source to target on open roads.
    // closed roads are not crossed.
    bool bfs_reachable(int source, int target) const;

    // iterative dfs. one vector per group of corners still joined by open roads.
    // each zone's ids are sorted, and zones are ordered by smallest id.
    // iterative, so a long street doesn't recurse down the call stack.
    vector<vector<int>> dfs_zones() const;

    // dijkstra with the binary heap. travel times are positive, so the first time a
    // node leaves the heap its distance is final. the heap has no decrease-key:
    // a better distance is pushed as a new entry, and a worse leftover is ignored.
    // closed roads are not crossed. nodes runs from source to target.
    Route dijkstra(int source, int target) const;

    // same dijkstra, but it fills every node. handy when you need lots of targets
    // from the same corner. closed roads are skipped.
    ShortestMap dijkstra_from(int source) const;

private:
    // parse the map text into nodes and an adjacency list.
    static CityGraph load(istream& in);

    // stop_at >= 0 ends the search when that node is settled. -1 runs to the end.
    ShortestMap search_from(int source, int stop_at) const;

    // blow up if this id isn't a corner.
    void require_node(int id) const;
    // where this road sits in from's adjacency list, or -1.
    int road_index(int from, int to) const;

    vector<CityNode> nodes_;
    vector<vector<Road>> adj_;
    int road_count_ = 0;
};

}  // namespace delivery
