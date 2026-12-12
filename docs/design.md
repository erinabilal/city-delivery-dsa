# Design report

The program simulates one depot, a road network, a fleet of trucks, and a book of packages. The engine in `core/` owns all of that state. The console and the web page call the same engine. They do not keep a second copy of the routes.

## Data structures

Each structure is written in this project. The only standard container underneath them is `std::vector`.

| Structure | Where it is used | Cost of the operation that matters |
| --- | --- | --- |
| Singly linked list, with a raw back pointer | The delivery log. Also the list of stops on a truck. | Push at either end is O(1). Walking to the nth stop is O(n). |
| Stack on a vector | The cargo on a truck, and the iterative DFS. | Push, pop, and top are O(1). |
| Circular queue on a vector of `std::optional` | Normal packages, in arrival order. | Push and pop are O(1). The buffer grows by doubling. |
| Binary heap on a vector | Express packages, and the Dijkstra frontier. The comparison returns true when the first argument ranks below the second, so the top is the one that should leave first. | Push and pop are O(log n). |
| AVL tree of orders, keyed by tracking id | Accept, find, and every state change looks the order up here. A duplicate id is rejected. | Search, insert, and delete are O(log n). |
| Adjacency lists, a vector of roads on each corner | The undirected city graph. Each road is stored in both directions and shares one open or closed flag. | Walking the neighbours of one corner is proportional to its degree. |

A truck's cargo stack matches its stop list. The last stop's packages are pushed first, so the next delivery is on top. A package added after the truck has left is pushed underneath, which keeps the packages already on top in front. After a closure, the surviving packages are pushed through a temporary stack so that order is rebuilt from the new stop list.

## Algorithms

**Accepting an order.** BFS asks whether the destination is reachable from the depot on open roads. That is O(V + E). The order is then inserted in the AVL tree and placed on the express heap or the normal queue. A package heavier than every truck is refused before an id is used.

**Dispatch.** Idle trucks are filled largest capacity first. The next waiting order is taken only when it fits. The truck does not skip it to reach a smaller order behind it. Express orders are taken before normal ones. One idle truck with K chosen stops costs the route plan below. A truck already on the road can accept one more order: it will return to the depot, pick that package up, and deliver it.

**Shortest paths.** Dijkstra from one source, using the binary heap, is O((V + E) log V). A road is relaxed only when the new distance is strictly smaller, so a tie keeps the parent found first. Closed roads are not relaxed. The simulation caches one tree per source. Later targets from that source reuse it. `road_time` still reports the minutes of a closed road. The searches are what refuse to travel it.

**Nearest neighbour.** Stop-to-stop distances are a vector of vectors, filled from the cached Dijkstra trees. Index 0 is the depot. From the current stop, the next stop is the closest unvisited one, with the smaller corner id breaking a tie. Building the order is O(K²) after the distances exist. The depot is fixed at both ends.

**2-opt.** The same distance matrix is reused. The search starts from the nearest-neighbour order and reverses a stretch of stops. The depot is not inside the reversed stretch. A reversal is kept only when the total distance falls. One pass that tries every pair of endpoints is O(K²). The search repeats until a full pass finds nothing. That can be shorter than nearest neighbour. It does not prove the tour is optimal, because a sequence of moves outside this reversal might still do better. Both orders, both travel times, both paths, and both ordering times are stored. The method chosen before dispatch is the one the truck actually drives. A later closure keeps the remaining stop order. It does not run 2-opt again.

**Driving.** One `step` is one minute. An edge of T minutes takes T steps. While the truck is between corners, its reported location is the corner it left, and `toward` is the next corner.

## Road closures

`Simulation::set_road_open` is the live edit. It closes or opens the undirected road, clears the Dijkstra cache, and reroutes every truck that is out.

- A truck in the middle of an edge finishes that edge, including when that edge is the one being closed. The minutes already driven stay in the travelled total. The new cost is that total plus the minutes still left.
- Remaining stops that are still reachable stay in order.
- A stop that is not reachable is tried again after the others. If that second chance works, its in-transit packages are marked Delayed. On an undirected graph this second chance does not open a new path, so Delayed is rare here. The state still exists so the table can show the word.
- A stop that is still unreachable puts its packages back to Pending and queues them again. The truck returns to the depot when it can. If it cannot move at all, it waits. The clock can still advance. Play and "run until idle" do not keep stepping a truck that is only waiting.

Each reroute writes a log line, `Rerouted`, with the truck id and the old and new cost, when the path, the cost, or the set of packages changed.

## The two interfaces

The console is a numbered menu. Commands 14, 15, and 16 choose the route method, close a road, and open a road. They were added after 0–13 so the older menu tests still match.

The page is a static desk: menu, toolbar, side panels, canvas, tables, status bar. JavaScript calls `loadDemo`, `generateCity`, `dispatch`, `step`, `setMethod`, and `setRoad`. Each call returns JSON built by hand in C++. A failed call returns `ok: false` and one sentence, and the page keeps the previous snapshot. The chosen route is drawn thick. The other route is drawn thin. A click closer to a road than to a corner toggles that road. A closer corner fills the destination field.

Themes are two CSS variable sets. The choice is stored in `localStorage` under `delivery-theme`. The first visit follows the operating system.

## Known limitations

- 2-opt does not guarantee an optimal route.
- The graph is undirected. Closing a road closes both directions.
- Because reachability is symmetric, moving an unreachable stop to the end of the tour does not make it reachable. The package returns to Pending.
- Dispatch will not skip an order that does not fit the remaining space.
- The generator connects corners at random. It is not a street map, and travel time is the straight-line distance rounded up to a whole minute.
- Labels are drawn only for small maps. Past 3,000 corners the page draws roads, the depot, and the trucks, and skips the per-corner marks.

## Measured times

These numbers are from a Release run of `bench/delivery_bench` on this machine. The same rows are in `bench/results.csv` and `bench/results.md`. Lookup times are the best of three passes. The linear search walks a `std::vector` of the orders. For 1,000 packages every id is looked up once. For 10,000 and 100,000 packages the pass is 1,000 ids spread across the book, so the per-lookup column is the fair comparison.

| Packages | AVL, whole pass | Linear, whole pass | AVL per lookup | Linear per lookup |
| --- | --- | --- | --- | --- |
| 1,000 | 0.050 ms | 0.262 ms | 0.050 µs | 0.262 µs |
| 10,000 | 0.253 ms | 5.317 ms | 0.253 µs | 5.317 µs |
| 100,000 | 0.663 ms | 148.786 ms | 0.663 µs | 148.786 µs |

A full Dijkstra search from the depot on a generated city of 5,000 corners took 0.736 ms, the mean of five searches. Dispatching 80 orders onto one truck in a city of 2,000 corners took 19.482 ms. Closing one road out of the depot and rebuilding that truck's route took 21.471 ms.

Route comparison, mean of 20 seeds, 80 corners, one order per stop. Travel time is the planned trip. Ordering time is only the nearest-neighbour scan and the 2-opt reversals, not the Dijkstra searches that fill the distance matrix. Below about one microsecond the clock jitters, which is why five stops show a tiny negative extra.

| Stops | Nearest neighbour | 2-opt | Time saved | Nearest ordering | 2-opt ordering | Extra ordering |
| --- | --- | --- | --- | --- | --- | --- |
| 5 | 193.7 min | 189.3 min | 2.27% | 0.440 µs | 0.275 µs | −0.165 µs |
| 10 | 502.7 min | 462.0 min | 8.10% | 0.750 µs | 1.736 µs | 0.986 µs |
| 20 | 979.2 min | 860.9 min | 12.08% | 1.766 µs | 2.436 µs | 0.670 µs |
| 50 | 2434.5 min | 2138.9 min | 12.14% | 6.287 µs | 12.724 µs | 6.437 µs |

Across those 80 tours, 2-opt was never longer than nearest neighbour, and every stop appeared once. The travel-time saving grows with the number of stops. The extra ordering work stays in microseconds. The Dijkstra work that builds the distance matrix is the larger part of dispatch.
