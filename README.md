# City-Wide Package Delivery and Routing Simulation

A C++17 simulation of package delivery across a city. Customers place orders, trucks leave a depot, and each truck follows a shortest path between stops. A package moves from Pending, to In Transit, to Delivered. A closure can send it back to Pending, or mark it Delayed when the truck can still reach that stop after the others.

The routing and the simulation live in C++. The console program and the web page only collect input and show the result. Nothing is stored on a server. The city, the orders, and the trucks stay in memory.

Live site: https://erinabilal.github.io/city-delivery-dsa/

## Features

- Load a map, or generate a city from a seed (50 to 10,000 corners, up to 100,000 orders). The same seed writes the same files.
- Accept orders by hand or from a text file. Express orders (priority above 0) leave before normal orders. A package heavier than every truck is refused.
- Dispatch idle trucks, largest capacity first. Choose nearest neighbour or 2-opt before the truck is loaded.
- Step one minute at a time, or run until every truck is idle. The page can play at 1x, 2x, 4x, or 8x.
- Close and reopen a road while trucks are out. Cached paths are dropped, and each truck out on the road gets a new route. A truck already on the closing road finishes that road first.
- The map draws closed roads in the closed colour, the chosen route as a thick line, and the other route as a thin line. The truck panel shows both travel times, the ordering time, and the percentage saved.
- Search by tracking id. The delivery log can be saved as CSV.

## Layout

| Path | Role |
| --- | --- |
| `core/` | Simulation engine. No user interface. |
| `cli/` | Numbered console menu. |
| `wasm/` | Emscripten bindings. JavaScript receives JSON and does not route. |
| `web/` | Static page: HTML, CSS, JavaScript, and the canvas map. |
| `tests/` | doctest tests, including closures, route comparison, and one full delivery. |
| `bench/` | Release timing program. Results are written to `bench/results.csv`. |
| `tools/` | Seeded generator for maps and orders. |
| `data/` | Sample maps and orders. |
| `docs/` | How to run the program, the website tutorial, sample demos, and the design report. |
| `third_party/doctest/` | Vendored doctest 2.5.3 header. |
| `bootstrap/` | Scripts that download CMake, doctest, and Emscripten into this folder. |
| `.github/workflows/ci.yml` | Native tests, WebAssembly build, and a Pages deploy that runs only after those pass. |

## File formats

A map is plain text.

```text
N M
id x y name
u v time
```

`N` is the number of corners and `M` is the number of undirected roads. Corner ids are `0` through `N - 1`. The depot in the samples is corner 0. Each road line is two corner ids and a travel time in minutes. The road can be travelled either way.

An order file is one package per line, with no header:

```text
sender,recipient,weight,priority,destination
```

`priority` above 0 means express. `destination` is a corner id. Names may contain spaces, but not commas.

## Requirements

To open the live site you only need a browser.

To clone the project and run it on your own machine you need:

- Git.
- Python 3, so you can serve the page. Opening the HTML file directly will not load the demo.
- A C++17 compiler already installed (`g++` 9 or newer, or `clang`) and `make`. The project does not install a compiler for you.
- CMake 3.20 or newer. The script below downloads a Linux copy into `.tools/cmake/` inside this folder.
- Emscripten 4.0.11, downloaded into `.tools/emsdk/` by the second script, if you want the web page. The console program does not need it.
- The doctest header at `third_party/doctest/doctest.h`, downloaded by the first script. It is only used to build the tests.

On Windows, use Ubuntu under WSL for the build. The downloaded tools are Linux programs and stay inside the project folder. `.tools/` is not part of the git repository.

## Clone and run it on your machine

The page on GitHub does not include `web/delivery.js`. That file is the simulation, and a local copy has to be built once.

1. Clone the repository and enter it:

   ```bash
   git clone https://github.com/erinabilal/city-delivery-dsa.git
   cd city-delivery-dsa
   ```

2. On Windows, install Ubuntu with `wsl --install -d Ubuntu` if you do not already have it, then open Ubuntu. A clone made in PowerShell sits on the Windows drive, which Ubuntu sees under `/mnt/c/`. Quote the path if it contains spaces:

   ```bash
   cd "/mnt/c/Users/YOUR-NAME/city-delivery-dsa"
   ```

   Replace `YOUR-NAME` with your Windows user name, and use the folder where you actually cloned the repository. If you cloned inside Ubuntu's home directory, `cd city-delivery-dsa` is enough.

3. Check the compiler with `g++ --version`, then download CMake, doctest, and Emscripten into this folder:

   ```bash
   bash bootstrap/fetch-local-tools.sh
   bash bootstrap/fetch-emsdk.sh
   ```

4. Build the page:

   ```bash
   source .tools/emsdk/emsdk_env.sh
   export PATH="$PWD/.tools/cmake/bin:$PATH"
   emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
   cmake --build build-wasm --parallel
   ```

   This writes `web/delivery.js`.

5. Start a local server from the project folder:

   ```bash
   python3 -m http.server 8765 --bind 127.0.0.1
   ```

   On Windows PowerShell, from the same folder, the matching command is `python -m http.server 8765 --bind 127.0.0.1`.

6. Open http://127.0.0.1:8765/web/ and click **Load demo**.

7. Stop the server with **Ctrl+C** in the terminal that started it. Closing the browser leaves the server running. The next time you want the page, start from step 5. Build again only after the C++ changes.

The same build also produces the console program at `build-wasm/cli/delivery_cli`, but a native build is easier to run. From the project folder:

```bash
.tools/cmake/bin/cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
.tools/cmake/bin/cmake --build build --parallel
./build/cli/delivery_cli
```

Type a number and press Enter. `0` quits.

Longer steps, the meaning of every control on the page, and three sample maps are in `docs/running.md`, `docs/website.md`, and `docs/demo.md`.
