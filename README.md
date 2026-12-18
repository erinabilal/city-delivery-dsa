# City delivery

A Windows program that simulates package delivery across a city. Trucks start at the depot, pick up packages, drive them to corners, and return. The window shows the map, the trucks, and a log of what happened.

## Run

Open Command Prompt in this folder and type:

```bat
delivery_gui.exe
```

The window is titled **City delivery**. Close it to stop the program.

## Demo

1. Click **Load demo**. The map shows 10 corners and 5 packages. One truck waits at the Depot.
2. Leave **Nearest** selected and click **Dispatch**. Four packages go on the truck. Eve stays pending because she does not fit.
3. Click **Step**. The truck icon moves along the blue route. The blue bar shows the time and how many packages are delivered.
4. Click the road between **Depot** and **Old Town**, not the corner dot. The road becomes a dotted line, a **Notice** card appears on the map, and the truck is sent another way. The log records the old cost and the new cost. Click the dotted road again to open it.
5. Click **Play**. The truck finishes the trip. Eve is picked up on a later run. **Pause** stops the motion.

**Reset** loads that same demo again.

To see the two route methods differ, click **Generate**, then **Dispatch**. The panel on the right shows both trip lengths. On the small demo they are often the same.

## What the buttons do

| Button | What it does |
|---|---|
| Load demo | Opens the built-in 10-corner city, 5 packages, and one truck. |
| Generate | In **Make a city**, builds a new city from the seed, node count, and order count. Same seed, same city. |
| Add truck | In **Trucks**, adds a truck with the capacity typed there. |
| Add package | In **Add a package**, accepts one package. Click a corner first so the destination fills in. |
| Dispatch | Loads waiting packages onto idle trucks and plans their routes. |
| Step | Moves the clock forward by one minute. |
| Play / Pause | Keeps stepping until you pause, or until a truck is stuck behind a closed road. |
| Reset | Reloads the last demo or the last generated city. |
| Nearest | The next dispatch sends each truck to the closest remaining stop, over and over. |
| 2-opt | Starts from that nearest order, then swaps stretches of the route when the whole trip gets shorter. The depot stays the start and the end. |
| x1, x2, x4, x8 | How fast Play runs. |
| Find | Looks up a tracking number and shows that package. |
| All packages | Every package and its state: Pending, In Transit, Delayed, or Delivered. |
| Trucks | Every truck: where it is, what it is carrying, and whether it is idle, driving, or waiting. |
| Log | Every event, oldest first. A reroute line includes the old cost and the new cost. |

## The window

The blue bar across the top is the running status: the time, how many trucks are driving, and how many packages are delivered, in transit, or still pending.

A **Notice** card sits on the right side of the map when something just happened: a road was closed or opened, a package was added, a destination was chosen, a truck is waiting, or an input was rejected. The card is cream with a brown stripe, and it disappears after a few seconds.

The left side has four boxes:

| Box | What you do there |
|---|---|
| Add a package | Type the sender, recipient, weight, and priority. The destination fills in when you click a corner. Then click **Add package**. The package waits until **Dispatch**. |
| Trucks | Set a capacity and click **Add truck**. Each row is one truck: idle, driving, or waiting, and how many packages it holds. A colored square matches that truck's icon on the map. Click a row to inspect it. |
| Make a city | Set the seed, number of corners, and number of orders, then click **Generate**. The same seed rebuilds the same city. **Load demo** above uses the sample map instead. |
| Find a package | Type a tracking number and click **Find**. |

**This truck**, on the right, is the truck you clicked. It says where that truck is, how full it is, and the packages on board by name. The first package in that list is the next one off the truck. Below that are the trip cost and the nearest and 2-opt lengths.

Along the bottom, **All packages** is every package and its state. **Trucks** is every truck. **Log** is every event, oldest first. A reroute line includes the old cost and the new cost.

## The map

Each corner is a dot. The Depot dot is larger. Hover the pointer on a dot and a blue ring appears around that dot. Click the dot to select it as the destination. The selected dot keeps a solid blue ring. Clicking beside the dot does not select it.

Click a road, away from the dots, to close it. A closed road is a dark dotted line. Click that dotted line again to open it. A truck already on a road finishes that road, then takes the new path. If a package can no longer be reached, it goes back to Pending and the truck heads home when the depot is still reachable.

Each truck is drawn as a small truck icon. Every truck has its own color, the same color as the square in the **Trucks** list and on **This truck**. The blue line is the route that truck is driving. A thinner brown line, when it shows, is the other route method.

The truck follows only the method that is highlighted. **This truck** still shows both lengths, in minutes, and the percent saved.

Express packages have a priority above 0. They are loaded before normal packages. Among express packages, the higher priority goes first. The same priority keeps the one that arrived earlier. A truck does not skip a package that does not fit.

## How it works

The city is a graph. Each corner keeps a list of the roads that leave it. Driving times come from Dijkstra, which uses a binary heap so the closest corner is tried first. Before a package is accepted, a queue searches outward from the depot to check that the destination can still be reached. A stack walks the city when a closure splits it into separate areas.

Every package is stored in an AVL tree by tracking number. Find, and every status change, looks the package up there.

Normal packages wait in a queue, first in first out. Express packages wait in a binary heap. Dispatch empties the express heap before it touches the normal queue.

Each truck's cargo is a stack, loaded so the next delivery is on top. The log is a linked list, oldest entry first.

Nearest and 2-opt only choose the order of stops. The graph, the heap, and the stack turn that order into the drive.

## The built-in map

There is no separate map file in this folder. The demo used by **Load demo** and by the tests is written into `core/samples.hpp`.

Ten corners: Depot, Old Town, Market, Station, Harbor, Hill, Park, West End, Industrial, Airport. Fifteen roads. Travel time is in minutes.

Five packages:

| Id | From | To | Weight | Priority | Corner |
|---|---|---|---|---|---|
| 1 | Ada | Bob | 2 | 0 | Station |
| 2 | Cara | Dan | 1 | 2 | Airport |
| 3 | Eve | Finn | 4 | 0 | Park |
| 4 | Gina | Hank | 1 | 5 | Harbor |
| 5 | Ivy | Jo | 3 | 2 | Industrial |

The truck capacity on that demo is 10. Gina, Cara, Ivy, and Ada are loaded (weight 7). Eve weighs 4 and stays pending.

**Generate** does not read a file. It builds a connected city from the numbers on the left. Nodes must be from 50 to 10000. Orders must be from 0 to 100000. Node 0 is always the depot.
