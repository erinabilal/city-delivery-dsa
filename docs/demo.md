# Sample demos

Three cities are included. The first is the one the website loads. The other two are for the console program, because the page cannot open an arbitrary map file. How to start each program is in `docs/running.md`. Corner 0 is the depot in every sample.

## 1. The ten-corner demo, on the website

This is `data/demo_map.txt` and `data/demo_orders.txt`. The page has its own copies and loads them with **Load demo**.

The corners are Depot, Old Town, Market, Station, Harbor, Hill, Park, West End, Industrial, and Airport. Fifteen roads join them. The five packages are:

| Id | From | To | Weight | Priority | Destination |
| --- | --- | --- | --- | --- | --- |
| 1 | Ada | Bob | 2 | 0, normal | 3 Station |
| 2 | Cara | Dan | 1 | 2, express | 9 Airport |
| 3 | Eve | Finn | 4 | 0, normal | 6 Park |
| 4 | Gina | Hank | 1 | 5, express | 4 Harbor |
| 5 | Ivy | Jo | 3 | 2, express | 8 Industrial |

1. Open the page and click **Load demo**. Capacity stays at 10. The status bar shows time 0 and 5 pending packages.
2. Leave **Route** on **Nearest** and click **Dispatch**. One truck takes Gina, Cara, Ivy, and Ada, in that order, because express packages leave first and Ada still fits. The load is 7. Eve stays Pending: her weight is 4, and 3 units of space are left, so the truck does not skip her. The truck panel shows the nearest cost and the 2-opt cost. On this small city those two trips are often the same length, so the thin line sits under the thick one and the saved percentage is 0.
3. Click **Step** once. The truck moves onto the road from Depot toward Old Town. The status bar shows time 1.
4. Click that road, on the line and not on the Depot or Old Town square. The status bar names the closure. The road changes to the closed colour. The thick route is redrawn for the rest of the trip. Open the **Log** tab. The new row is Rerouted, and the note has the old cost and the new cost. The truck is allowed to finish the road it is already on.
5. Click the same road again. The status bar says the road was opened.
6. Click **Play**. The truck delivers the four packages and returns to the depot. Play then dispatches Eve and finishes her trip. It stops with `All trucks are idle.` Every row in **Packages** says Delivered.

**Reset** puts the five packages back to Pending and the clock back to 0.

To see a gap between the two route methods on the page, click **Generate** with seed `7`, nodes `50`, orders `20`, and capacity `10`. Dispatch once with **Nearest**, read the saved percentage, then **Reset**, switch **Route** to **2-opt**, and dispatch again. The thick line follows the method you picked.

## 2. The same city, in the console

Start `./build/cli/delivery_cli` from a native build. Type each of these on its own line. Use the real path of the clone if it is not the path below.

```text
1
/absolute/path/to/city-delivery-dsa/data/demo_map.txt
0
2
10
4
/absolute/path/to/city-delivery-dsa/data/demo_orders.txt
5
8
6
15
0
1
16
0
1
7
0
```

What those answers do:

1. `1` loads the map. The next line is the file. `0` is the depot.
2. `2` then `10` adds a truck that can carry 10.
3. `4` loads the five orders.
4. `5` dispatches. The line `Dispatched. Waiting express 0, normal 1.` means Eve is still waiting. The next lines are the nearest cost, the 2-opt cost, and the percentage saved.
5. `8` prints the truck, the stop list, and the cargo stack.
6. `6` advances one minute.
7. `15`, then `0`, then `1`, closes the road between the depot and Old Town.
8. `16`, then `0`, then `1`, opens it again.
9. `7` runs until the trucks are idle. The summary should end with `Delivered 5, in transit 0, pending 0.`
10. `0` quits.

Menu `11` prints the log, including the Rerouted line, if you want to read it before quitting.

## 3. A city where 2-opt is shorter

Files: `data/compare_map.txt` and `data/compare_orders.txt`.

Six corners: Depot, North, West, East, South, and Centre. Every pair has a road, and the travel time is the distance along the grid. Five packages of weight 1 go to corners 1 through 5. One truck of capacity 10 can take all of them.

```text
1
/absolute/path/to/city-delivery-dsa/data/compare_map.txt
0
2
10
4
/absolute/path/to/city-delivery-dsa/data/compare_orders.txt
14
1
5
8
0
```

`14` then `1` selects nearest neighbour. Dispatch prints a nearest cost of 80 and a 2-opt cost of 64, which is 20.0% saved. The truck is given the nearest trip, so its own cost is 80. Menu `8` prints that stop list.

Quit, start the program again, and repeat the load. Use `14` then `2` before `5`. That selects 2-opt. The truck's cost is then 64, and menu `8` shows the shorter stop order. Both orders visit every corner once and both start and end at the depot. 2-opt is shorter here. It is still not a guarantee that no shorter trip exists.

## 4. A road closure that cuts a stop off

Files: `data/line_map.txt` and `data/line_orders.txt`.

Three corners in a line: Depot, Shop, and Yard. The only roads are Depot–Shop (4 minutes) and Shop–Yard (1 minute). One package goes to Yard.

```text
1
/absolute/path/to/city-delivery-dsa/data/line_map.txt
0
2
5
4
/absolute/path/to/city-delivery-dsa/data/line_orders.txt
5
6
15
1
2
9
7
0
```

`5` dispatches the package. `6` drives the truck onto Depot–Shop. `15` then `1` and `2` closes Shop–Yard, which is the only way into Yard.

The package goes back to Pending, because Yard can no longer be reached. Menu `9` shows that state. `7` sends the truck back to the depot and then stops, with the package still pending, because the closed road is still in the way. `0` quits.

Open the road with menu `16`, corners `1` and `2`, then dispatch and run until idle if you want the delivery to finish.
