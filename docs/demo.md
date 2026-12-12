# Five-minute demo

Use the web page, served locally or from GitHub Pages. The script needs a road closure and a route comparison. Talk while the map is visible. About five minutes.

## 0:00 Load the desk

Open the page. If the theme is dark, use View → Light so the room can see the grid. Click **Load demo**.

Say: this is a 10-corner city. The depot is the larger square. Five packages are Pending. Express packages are the ones with a priority above 0. They are Cara, Gina, and Ivy. Ada and Eve are normal.

Point at the Packages table. The state is written as a word, not only a colour.

## 0:45 Compare the two routes

Leave **Route** on **Nearest**. Click **Dispatch**.

One truck takes Gina, Cara, Ivy, and Ada. Eve stays Pending because her weight does not fit in the space that is left. The truck does not skip her and take a later package instead.

On the map, the thick line is the route the truck will drive. The thin line is the other method, computed on the same stops before the truck was loaded. On this small demo the two tours are often the same length, so the thin line sits under the thick one. A generated city with more stops makes the gap easy to see. Read the truck panel either way: nearest travel time, 2-opt travel time, the time spent ordering the stops, and the percentage saved.

Say: nearest neighbour always drives to the closest stop it has not visited. 2-opt starts from that order and reverses a stretch of the tour only when the reversal is strictly shorter. The depot stays at both ends. 2-opt can be shorter. It is not a proof that the tour is the shortest possible.

## 2:00 Drive, then close a road

Click **Step** once. The truck leaves the depot and sits part of the way along the first road. The status bar shows the time.

Click that road, on the line and not on a corner. The status bar says the road was closed. The road changes to the closed colour. The thick route is redrawn around it, and the Log tab gains a Rerouted line with the old cost and the new cost.

Say: the distance cache was cleared, because a closed road changes every later search. The truck was already on this road, so it is allowed to finish it. From the next corner it takes the new path. Stops that are still reachable keep their order. 2-opt is not run again.

If you closed a road the truck will not use, say that the cost stays the same and the package stays In Transit.

## 3:15 A stop that cannot be reached

Reset, dispatch again, step once, and close the only road that leads to a stop still ahead of the truck. On the demo map, a reliable way to show a cut-off is the console or a generated line, but on this map you can close roads until a remaining stop has no open path.

Say what the program does: the package goes back to Pending and is queued again. The truck goes home if the depot is still reachable. If the truck has no open road at all, it waits, and Play pauses with "A truck is waiting for a road to reopen." Opening the road builds a new route and the truck moves.

## 4:10 Reopen and finish

Click the closed road again. The status bar says it was opened. Press **Play**. The truck finishes the remaining stops and returns to the depot. Play stops with "All trucks are idle." The Packages table shows Delivered, with a time in the log.

If Eve was left behind, Play dispatches her on the next free truck before it stops.

## If the projector is the console instead

The same story is menu numbers 1, 2, 4, 14, 5, 6, 15, 16, and 7. After 5, read the nearest and 2-opt line. After 15, read the Rerouted log line from menu 11.
