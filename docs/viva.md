# Viva questions

Short answers for a five-to-ten minute viva. The design report in `docs/design.md` has the matching complexity.

## 1. Why is `std::vector` the only standard container?

The project builds the other containers itself, so the course can see the code. A vector is the storage underneath the stack, the circular queue, the binary heap, and the graph's adjacency lists. `std::string` is allowed for names. `std::optional` holds an empty slot in the circular queue. A raw C array is not used, except for `argv` in `main`.

## 2. Why is an AVL tree used for tracking ids?

Lookup, insert, and the check for a duplicate id are O(log n). A hash table would be O(1) on average and is not allowed. A linear scan of a vector is O(n). The benchmark times both on 1,000, 10,000, and 100,000 packages. The AVL stays balanced because each insert and delete repairs the height on the way back up. Duplicate ids are rejected.

## 3. Why a binary heap for express orders and a queue for normal orders?

Express orders must leave in priority order. The heap's top is the highest priority, and an equal priority keeps the earlier arrival. Insert and remove-top are O(log n). Normal orders leave in the order they arrived, so a circular queue on a vector is enough and each push or pop is O(1). Dispatch always takes an express order before a normal one.

## 4. Why Dijkstra rather than BFS for a truck's path?

BFS finds the path with the fewest roads. Roads here have different travel times, so the cheapest path is not always the one with the fewest edges. Dijkstra uses the project's binary heap and adds a road only when the new distance is strictly smaller, which keeps the first parent when two paths tie. It refuses to add a distance that would overflow a 64-bit integer. Closed roads are skipped.

## 5. Where is BFS used?

BFS answers "can this package reach its destination at all?" before an order is accepted. It also supports the check inside a reroute. It ignores closed roads. Its cost is O(V + E).

## 6. Where is DFS used?

Iterative DFS, with the project's stack, finds the connected zones of the city. A closed road splits a zone. The search is O(V + E). It is iterative so a large map cannot overflow the call stack.

## 7. How does nearest neighbour choose the stop order?

The depot is fixed at both ends. From the current corner it picks the unvisited stop with the smallest shortest-path distance, and the smaller corner id breaks a tie. That is O(K²) once the stop-to-stop distances are known. It can lock the truck into a long return. It does not try the other orders.

## 8. What does 2-opt change, and why is the result not optimal?

2-opt starts from the nearest-neighbour order. It reverses a stretch of stops, leaving the depot fixed at both ends, and keeps the reversal only when the tour distance falls. Each pass is O(K²). It stops when no reversal helps. A later, different move might still shorten the tour, so the result is a better heuristic, not a guarantee of the shortest route. The tests check that it is never longer than nearest neighbour and that every stop appears once.

## 9. What happens if a road closes while a truck is on it?

The truck finishes that road. The minutes already spent stay in the travelled total. From the corner at the end of that road, the rest of the route is rebuilt. The distance cache is cleared first, so the new path cannot reuse a search that still thought the road was open.

## 10. What happens if a stop can no longer be reached?

The truck first keeps every remaining stop that is still reachable, in the same order. A stop that failed is tried again after those, because a later corner might open a way through. On this undirected map that second chance does not create a new path: if a later stop could reach it, the truck could already reach it. If it is still unreachable, the package returns to Pending and is queued again, and the truck heads for the depot when the depot is reachable. If nothing is reachable, the truck waits until a road opens. The Delayed state is used only when that second chance succeeds.

## 11. Why must a closure clear the Dijkstra cache?

The cache stores one shortest-path tree per source corner. A closed or reopened road can change every tree. Rebuilding a route from a stale tree would drive down a road that is shut, or miss a road that just opened. The next search fills the cache again.

## 12. What is the complexity of one Dijkstra search here?

With a binary heap, one search from a source is O((V + E) log V). Planning a route runs that search once per distinct corner it needs, and later targets from the same source reuse the tree. A closure throws those trees away.

## 13. Why is the cargo stored in a stack?

The last delivery the truck will make is pushed first, so it sits at the bottom. The next delivery is on top. At a stop the truck pops while the top package is for that corner. A package added in the middle of a trip is pushed under the stack, so the packages already on top are still delivered first. The stop list and the stack stay in the same order. Rebuilding them after a closure uses a temporary stack so that order survives.

## 14. Why does the web page not compute routes?

The page draws the map, reads clicks, and calls into the WebAssembly module. Every decision — which truck, which stop order, which path, what a closure does — stays in the C++ engine. The module returns one JSON snapshot. If a call fails, the page keeps the last good snapshot and puts one sentence in the status bar. There is no backend.

## 15. What are the known limits?

2-opt does not guarantee an optimal tour. The city graph is undirected, so closing one direction closes both, and the Delayed second pass rarely applies. A truck will not skip a waiting order that does not fit, even if a later smaller order would. The generator's roads are a random connected graph, not a real street map. The play button is a timer in JavaScript. One step is still one minute inside the engine. Very large maps drop corner labels and, past 3,000 corners, the individual corner marks, so the canvas can still draw the roads.
