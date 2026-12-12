#include "generator.hpp"

#include <fstream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace delivery {
namespace {

struct Edge {
    int from = 0;
    int to = 0;
    int time = 0;
};

int pick(std::mt19937& rng, int low, int high) {
    return std::uniform_int_distribution<int>(low, high)(rng);
}

int travel_minutes(int dx, int dy) {
    const long long square = static_cast<long long>(dx) * dx + static_cast<long long>(dy) * dy;
    int minutes = 0;
    while (static_cast<long long>(minutes) * minutes < square) {
        ++minutes;
    }
    if (minutes < 1) {
        minutes = 1;
    }
    return minutes;
}

}  // namespace

GeneratedCity generate_city(std::uint32_t seed, int nodes, int orders) {
    if (nodes < 50 || nodes > 10000) {
        throw std::runtime_error("Node count must be from 50 to 10000");
    }
    if (orders < 0 || orders > 100000) {
        throw std::runtime_error("Order count must be from 0 to 100000");
    }

    std::mt19937 rng(seed);
    int width = 1;
    while (width * width < nodes) {
        ++width;
    }

    struct Point {
        int x = 0;
        int y = 0;
    };
    std::vector<Point> place(static_cast<std::size_t>(nodes));
    for (int id = 0; id < nodes; ++id) {
        place[static_cast<std::size_t>(id)].x = (id % width) * 10 + pick(rng, 0, 4);
        place[static_cast<std::size_t>(id)].y = (id / width) * 10 + pick(rng, 0, 4);
    }

    std::vector<std::vector<int>> neighbors(static_cast<std::size_t>(nodes));
    std::vector<Edge> roads;
    const auto add_road = [&](int left, int right) {
        if (left == right) {
            return;
        }
        if (left > right) {
            std::swap(left, right);
        }
        for (const int other : neighbors[static_cast<std::size_t>(left)]) {
            if (other == right) {
                return;
            }
        }
        const Point& a = place[static_cast<std::size_t>(left)];
        const Point& b = place[static_cast<std::size_t>(right)];
        neighbors[static_cast<std::size_t>(left)].push_back(right);
        neighbors[static_cast<std::size_t>(right)].push_back(left);
        roads.push_back(Edge{left, right, travel_minutes(a.x - b.x, a.y - b.y)});
    };

    // Each new corner joins some earlier corner, so a walk from the depot exists.
    for (int id = 1; id < nodes; ++id) {
        add_road(id, pick(rng, 0, id - 1));
    }
    for (int extra = 0; extra < nodes; ++extra) {
        add_road(pick(rng, 0, nodes - 1), pick(rng, 0, nodes - 1));
    }

    GeneratedCity city;
    city.nodes = nodes;
    city.roads = static_cast<int>(roads.size());
    city.orders = orders;

    city.map_text += std::to_string(nodes) + " " + std::to_string(city.roads) + "\n";
    for (int id = 0; id < nodes; ++id) {
        const Point& point = place[static_cast<std::size_t>(id)];
        const std::string name = id == 0 ? "Depot" : "Corner " + std::to_string(id);
        city.map_text += std::to_string(id) + " " + std::to_string(point.x) + " " +
                         std::to_string(point.y) + " " + name + "\n";
    }
    for (const Edge& road : roads) {
        city.map_text += std::to_string(road.from) + " " + std::to_string(road.to) + " " +
                         std::to_string(road.time) + "\n";
    }

    const std::vector<std::string> people = {
        "Ada",  "Bram", "Cara",  "Diego", "Eve",  "Farah", "Gina", "Hiro",
        "Ivy",  "Jules", "Kai",  "Lina",  "Milo", "Noor",  "Omar", "Priya"};
    for (int n = 0; n < orders; ++n) {
        const std::string& sender = people[static_cast<std::size_t>(pick(rng, 0, 15))];
        const std::string& recipient = people[static_cast<std::size_t>(pick(rng, 0, 15))];
        const int weight = pick(rng, 1, 10);
        int priority = 0;
        if (pick(rng, 0, 4) == 0) {
            priority = pick(rng, 1, 5);
        }
        const int destination = pick(rng, 1, nodes - 1);
        city.orders_text += sender + "," + recipient + "," + std::to_string(weight) + "," +
                            std::to_string(priority) + "," + std::to_string(destination) + "\n";
    }
    return city;
}

void write_generated_city(const GeneratedCity& city, const std::string& map_path,
                          const std::string& orders_path) {
    const auto write_one = [](const std::string& path, const std::string& text) {
        std::ofstream out(path);
        if (!out) {
            throw std::runtime_error("Cannot write file: " + path);
        }
        out << text;
        if (!out) {
            throw std::runtime_error("Cannot write file: " + path);
        }
    };
    write_one(map_path, city.map_text);
    write_one(orders_path, city.orders_text);
}

}  // namespace delivery
