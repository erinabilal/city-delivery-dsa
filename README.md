# City-Wide Package Delivery and Routing Simulation

A C++17 simulation of package delivery across a city. Customers place orders, trucks leave a depot, and each truck follows a shortest path between stops. A package moves from Pending, to In Transit, to Delivered. A closure can send it back to Pending, or mark it Delayed when the truck can still reach that stop after the others.

The routing and the simulation live in C++. The console program and the web page only collect input and show the result. Nothing is stored on a server. The city, the orders, and the trucks stay in memory.

Live site: `https://<your-github-user>.github.io/<your-repo>/`

That address is a placeholder. The page is not published until you push this folder and turn on GitHub Pages. The steps are at the end of this file.

![Dispatch desk, light theme](docs/screenshots/desk-light.png)

*Placeholder. Save a screenshot of the light desk here.*

![Dispatch desk, dark theme](docs/screenshots/desk-dark.png)

*Placeholder. Save a screenshot of the dark desk here.*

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
| `data/` | The 10-corner demo map and five demo orders. |
| `docs/` | Design report, demo script, and viva notes. |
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

`N` is the number of corners and `M` is the number of undirected roads. Corner ids are `0` through `N - 1`. The depot in the demo is corner 0. Each road line is two corner ids and a travel time in minutes. The road can be travelled either way.

An order file is one package per line, with no header:

```text
sender,recipient,weight,priority,destination
```

`priority` above 0 means express. `destination` is a corner id. Names may contain spaces, but not commas.

The demo files are `data/demo_map.txt` and `data/demo_orders.txt`. Copies used by the page are `web/demo_map.txt` and `web/demo_orders.txt`.

## Requirements

- A C++17 compiler already on the machine (`g++` 9 or newer, or `clang`).
- CMake 3.20 or newer. Locally this is the official Linux binary under `.tools/cmake/`.
- The doctest header at `third_party/doctest/doctest.h`.
- For the page, Emscripten 4.0.11 under `.tools/emsdk/`, and a browser.

Tools downloaded by the bootstrap scripts stay inside this project. `.tools/` is gitignored. The system package manager is not used for those tools.

## Fetch CMake and doctest

From the project directory, in Linux or in Ubuntu on WSL:

```bash
bash bootstrap/fetch-local-tools.sh
```

The script downloads two pinned archives and checks their SHA-256 sums:

- CMake 4.5.1 Linux x86_64, unpacked to `.tools/cmake/`
- doctest 2.5.3, with `doctest.h` extracted to `third_party/doctest/doctest.h`

doctest is MIT licensed. The notice stays inside the header. Commit that header with the project. Leave `.tools/` untracked.

## Native build

`g++` and `make` need to be available already (`g++ --version`). Then:

```bash
.tools/cmake/bin/cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
.tools/cmake/bin/cmake --build build --parallel
.tools/cmake/bin/ctest --test-dir build --output-on-failure
```

The test binary is `build/tests/delivery_tests`. The console program is `build/cli/delivery_cli`. The generator is `build/tools/generate_city`.

AddressSanitizer and UndefinedBehaviorSanitizer use a separate directory:

```bash
.tools/cmake/bin/cmake -S . -B build-san -DCMAKE_BUILD_TYPE=Debug -DDELIVERY_SANITIZE=ON
.tools/cmake/bin/cmake --build build-san --parallel
./build-san/tests/delivery_tests
```

An optimised benchmark writes `bench/results.csv` and `bench/results.md`:

```bash
.tools/cmake/bin/cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
.tools/cmake/bin/cmake --build build-release --parallel
./build-release/bench/delivery_bench
```

## Windows (WSL)

Use Ubuntu under WSL. The build commands are the Linux commands above. They run inside WSL, and the downloaded files still land in this project folder.

1. Install WSL with Ubuntu if this PC does not have it yet. In PowerShell:

   ```powershell
   wsl --install -d Ubuntu
   ```

   Restart if Windows asks you to, then create the Linux user.

2. Open Ubuntu (Start menu, or `wsl` from PowerShell).

3. Go to this project. A path with spaces needs quotes:

   ```bash
   cd "/mnt/c/Users/Bilal/Documents/erina project/dsa project"
   ```

4. Check the compiler with `g++ --version`, then run the fetch script and the CMake commands from the Linux section.

Building on `/mnt/c` is slower than on the Linux filesystem. That is fine for this project.

## Run the page on this computer

Emscripten is downloaded into the project, not installed system-wide:

```bash
bash bootstrap/fetch-emsdk.sh
source .tools/emsdk/emsdk_env.sh
export PATH="$PWD/.tools/cmake/bin:$PATH"
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-wasm --parallel
```

`fetch-emsdk.sh` clones Emscripten 4.0.11 into `.tools/emsdk` and activates it. The build writes `web/delivery.js`. That file is gitignored because CI builds it again.

Serve the project folder and open the page:

```bash
python3 -m http.server 8765 --bind 127.0.0.1
```

Open `http://127.0.0.1:8765/web/`.

On Windows, the same page can be served with `py -m http.server 8765 --bind 127.0.0.1` from the project folder. Use a local server. Opening `index.html` as a file will not load the demo text.

Load demo, pick Nearest or 2-opt, then Dispatch. Click a corner to fill the destination box. Click a road, closer to the line than to a corner, to close or reopen it. Play runs until the trucks are idle, or pauses with one sentence if a truck is waiting for a road.

## Console

Run `build/cli/delivery_cli` and type a number on each line.

| Number | Action |
| --- | --- |
| 1 | Load a map file |
| 2 | Add a truck |
| 3 | Add one order |
| 4 | Load an order file |
| 5 | Dispatch |
| 6 | Step one minute |
| 7 | Run until idle |
| 8 | Show trucks |
| 9 | Show orders |
| 10 | Search by tracking id |
| 11 | Show the log |
| 12 | Save the log as CSV |
| 13 | Generate a city |
| 14 | Choose nearest neighbour or 2-opt |
| 15 | Close a road |
| 16 | Open a road |
| 0 | Quit |

After dispatch, the program prints both route costs, the time spent ordering the stops, and the percentage saved.

## Publish on GitHub Pages

This repository is not pushed from here. You push it yourself.

1. Create an empty GitHub repository and push this project to the `main` or `master` branch. Do not commit `.tools/`, `build/`, `build-san/`, `build-release/`, `build-wasm/`, or `web/delivery.js`. Those are ignored.
2. On GitHub, open **Settings → Pages → Build and deployment**, and set **Source** to **GitHub Actions**.
3. Push to `main` or `master`. The workflow in `.github/workflows/ci.yml` then:
   - installs a compiler and CMake on Ubuntu 24.04 and runs the native tests
   - clones Emscripten 4.0.11 on the runner, builds `web/delivery.js`, and uploads the `web/` folder
   - deploys that folder to GitHub Pages only after both of those jobs succeed, and only for a push to `main` or `master`
4. When the deploy job finishes, the site is at `https://<your-github-user>.github.io/<your-repo>/`.
5. Pull requests run the tests and the WebAssembly build. They do not deploy.

The `apt-get` lines in the workflow run on GitHub's Ubuntu runner. They do not install anything on your PC.

## Design notes

The design report, the five-minute demo script, and fifteen viva questions are in `docs/`. 2-opt never keeps a change that makes the trip longer, and it still does not guarantee a shortest tour. Measured times from the release benchmark are in `bench/results.md`.
