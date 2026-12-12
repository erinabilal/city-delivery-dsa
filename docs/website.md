# Website tutorial

Open https://erinabilal.github.io/city-delivery-dsa/ or, on your own machine, http://127.0.0.1:8765/web/ after the server in `docs/running.md` is running.

The window is a desk. Across the top is a menu and a toolbar. Down the left are the city and order forms. The middle is the map, with tables underneath. The right side describes the selected truck. The bottom strip is the status bar. One sentence there is how the page reports success and failure.

Drag the vertical bars to widen a side panel. Drag the horizontal bar to give more room to the map or to the tables.

## Status bar

The status bar is the blue strip at the bottom. Before a city is loaded it says `Load a map first.` After a city is loaded it shows the clock, how many trucks are driving, and how many packages are delivered, in transit, and pending. If any package is Delayed, that count is added at the end.

A refused action replaces that summary with one sentence, such as `Enter a sender and a recipient.` or `No truck can carry this weight.` The last good city stays on screen.

## Menu

**File**

- **Load demo** loads the 10-corner city and the five sample packages, and adds one truck. The truck capacity is whatever is typed in the Capacity box. The usual value is 10.
- **Open order file** reads a text file of extra packages and adds them to the current city. The file format is in the README. This does not replace the map.

**View**

- **Light** and **Dark** switch the colours. The choice is remembered in this browser. The first visit follows the operating system. The word at the right of the menu bar names the theme that is on.

**Run**

These four entries do the same work as the toolbar buttons **Dispatch**, **Step**, **Play**, and **Reset**.

## Toolbar

**Route** is a list with **Nearest** and **2-opt**. Pick one before you dispatch. Nearest neighbour always drives to the closest stop that is still left. 2-opt starts from that order and keeps a change only when the trip gets shorter. The depot stays at both ends. 2-opt can be shorter. It does not promise the shortest possible trip.

**Dispatch** gives waiting packages to idle trucks. The largest truck is filled first. Express packages, the ones with priority above 0, leave before normal ones. A truck does not skip a package that does not fit in the space it has left. After dispatch, the selected truck's panel shows both travel times, the time spent ordering the stops, and the percentage saved.

**Step** moves the clock forward by one minute. A road that takes four minutes takes four steps to finish.

**Play** keeps stepping on its own. Click it again and it becomes **Pause**. While it is playing, the Run menu shows Pause as well.

**Speed** is 1x, 2x, 4x, or 8x. 1x is about one minute of simulation time every 0.4 seconds. The faster settings divide that wait. 4x is the one selected when the page opens.

**Reset** throws away the current trip and loads the same city again: the same demo, or the same generated city. Packages you typed by hand after that load are cleared. The Route choice on the toolbar stays where you left it.

**Tracking id** and **Find** select one package. Type the id, for example `4`, and click **Find**. The Packages table jumps to that row. If the id does not exist, the status bar says so.

## City panel

**Load demo** is the same action as File → Load demo.

**Seed**, **Nodes**, **Orders**, and **Capacity** are the inputs for **Generate**.

- Seed is any whole number from 0 to 4294967295. The same seed, node count, and order count always build the same city.
- Nodes must be from 50 to 10000.
- Orders must be from 0 to 100000.
- Capacity is the carrying limit of the first truck, and it must be greater than 0.

**Generate** builds that city, writes the corners and roads, loads the orders, and adds one truck of the given capacity. Corner 0 is the depot. The other corners are named Corner 1, Corner 2, and so on.

**Add truck** adds another truck to the city that is already loaded. It uses the Capacity box. The new truck is idle at the depot until the next dispatch.

## Order panel

**Sender** and **Recipient** are names. Both are required.

**Weight** is a whole number. A package heavier than every truck is refused, and no tracking id is used.

**Priority** is a whole number. A value above 0 makes the package express. Express packages are dispatched before normal ones. A higher number leaves first. If two express packages share a priority, the one accepted earlier leaves first.

**Destination** is a corner id. You can type it, or click a corner on the map. A click on a corner fills this box and the status bar names that corner. The destination has to be a corner that exists, and the depot has to be able to reach it on open roads.

**Add order** accepts the package and gives it the next tracking id. It stays Pending until a dispatch loads it.

**Open order file** is the same action as File → Open order file.

## Map

The larger square is the depot. Other corners are smaller squares. On a city of 60 corners or fewer, every corner is named. Between 61 and 200, only the depot is named. After that, names are hidden. After 3000 corners, the individual corner marks are hidden as well. Roads, the depot, and the trucks are still drawn.

A truck is the square drawn on top of the map, with its id beside it on a small map. While it is between two corners, the square slides along that road.

The thick line is the route the selected truck will drive. The thin line is the other route method, computed on the same stops. When both methods produce the same trip, the thin line sits under the thick one.

An open road uses the ordinary road colour. A closed road uses the closed colour.

Click a corner to set the Destination field. Click a road, closer to the line than to a corner, to close it. Click that road again to open it. The status bar says which road changed, for example `Closed the road from Depot to Old Town.` A truck already on the road you close is allowed to finish that road. Its later path is then rebuilt, and the log records the old cost and the new cost.

## Tables

Click a column title to sort by that column. Click the same title again to reverse the sort. A very long table shows the first rows plus the selected row, and a note above the table says how many are hidden. Find still reaches any tracking id.

**Packages** lists every order: id, state, sender, recipient, weight, priority, and destination. The state is a word.

- **Pending** means no truck is carrying it.
- **In Transit** means a truck has loaded it and has not delivered it.
- **Delayed** means it is on a truck, and its stop could not be visited until later stops were tried.
- **Delivered** means it has reached its destination.

**Trucks** lists every truck: id, capacity, location, load, planned travel cost, and whether it is Idle, Driving, or Waiting. Click a row to select that truck. The map and the right-hand panel follow the selection.

**Log** is the history of the city. Each row has the simulation time, the tracking id, the event, and a note. The events are Accepted, Selected, InTransit, Delivered, Delayed, and Rerouted. A Rerouted note looks like `truck 1 cost 37 to 38`.

**Save log** downloads that table as a CSV file named `delivery-log.csv`.

## Truck panel

The heading is the selected truck, for example Truck 1. Under it:

- Capacity is the most weight it can carry.
- Load is the weight it is carrying now.
- Cost is the planned travel time of its current route, in minutes.
- Idle, Driving, or Waiting is what it is doing. Waiting means a closed road has left it with nowhere to drive. Opening a road can give it a path again.
- Location is the corner it last left, or the corner where it is parked.
- After a dispatch, one line gives both methods, for example `Nearest 37 (0.012 ms). 2-opt 37 (0.020 ms). Saved 0.0%.` The times in parentheses are how long the ordering took, not how long the truck drives.
- Stops are the corner ids still on the plan, with the depot at both ends.
- Stack is the cargo from the top of the stack down. The top package is the next one the truck can deliver.

If no city is loaded, the panel says `Load a map first.` If the city has no truck, it says `Add a truck to carry orders.`

## What Play does by itself

Play steps any truck that is driving. When every truck is idle and packages are still waiting, it dispatches again, then keeps going. It pauses with `All trucks are idle.` when the work is finished.

If a truck is waiting for a closed road and nothing else can move, Play pauses with `A truck is waiting for a road to reopen.` Open the road, then press Play again.

If packages are still waiting but no truck can take the next one, Play pauses with `Stopped. N orders are still waiting.`
