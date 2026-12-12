# Run the program on your machine

The published page is https://erinabilal.github.io/city-delivery-dsa/. Use this file when you want a copy of your own.

## What has to be installed first

- Git.
- Python 3.
- A C++17 compiler and `make`. On Ubuntu that is the `build-essential` package if `g++ --version` fails. This project does not install the compiler.
- A browser.

CMake, doctest, and Emscripten are downloaded into `.tools/` inside the project. They are not installed on the rest of the computer, and they are not stored in git.

Windows builds go through Ubuntu on WSL. Open Ubuntu, then `cd` into the clone. A folder on the Windows drive is under `/mnt/c/`. Quote the path if it contains spaces:

```bash
cd "/mnt/c/Users/YOUR-NAME/city-delivery-dsa"
```

Replace `YOUR-NAME` with your Windows user name. If you cloned inside Ubuntu's home directory, `cd city-delivery-dsa` is enough.

## Clone

```bash
git clone https://github.com/erinabilal/city-delivery-dsa.git
cd city-delivery-dsa
```

If the folder is already on the machine, skip the clone and `cd` there.

## Build the web page

Run this once, and again only after C++ files change.

```bash
bash bootstrap/fetch-local-tools.sh
bash bootstrap/fetch-emsdk.sh
source .tools/emsdk/emsdk_env.sh
export PATH="$PWD/.tools/cmake/bin:$PATH"
emcmake cmake -S . -B build-wasm -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-wasm --parallel
```

`fetch-local-tools.sh` places CMake 4.5.1 in `.tools/cmake/` and doctest 2.5.3 in `third_party/doctest/`. `fetch-emsdk.sh` places Emscripten 4.0.11 in `.tools/emsdk/`. The build writes `web/delivery.js`.

## Start the page

From the project folder:

```bash
python3 -m http.server 8765 --bind 127.0.0.1
```

Leave that terminal open. In the browser open:

http://127.0.0.1:8765/web/

Click **Load demo**. A guide to every button is in `docs/website.md`. A short demo using the sample files is in `docs/demo.md`.

On Windows, you can start that same server from PowerShell after the WSL build has finished. Open PowerShell in the project folder and run:

```powershell
python -m http.server 8765 --bind 127.0.0.1
```

If the command says the port is already in use, a server from last time is still running. Open the same address, or stop that server and start it again.

## Stop the page

Click the terminal where the server is running and press **Ctrl+C**. The address stops working until you start the server again. Closing the browser tab does not stop it.

## Start it again later

If `web/delivery.js` is already there, you only repeat the server command and open http://127.0.0.1:8765/web/. You do not need to build again.

## Run the console program

This build does not need Emscripten.

```bash
.tools/cmake/bin/cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
.tools/cmake/bin/cmake --build build --parallel
./build/cli/delivery_cli
```

Each answer goes on its own line. The menu numbers are:

| Number | Action |
| --- | --- |
| 1 | Load a map file. It then asks for the depot id. Use `0` for every sample map. |
| 2 | Add a truck. It asks for the carrying capacity. |
| 3 | Add one order. It asks for sender, recipient, weight, priority, and destination. |
| 4 | Load an order file. |
| 5 | Dispatch waiting orders onto trucks. |
| 6 | Advance the clock by one minute. |
| 7 | Keep going until every truck is idle, or until a truck is blocked by a closed road. |
| 8 | Show each truck, its stops, and its cargo stack. |
| 9 | Show every order. |
| 10 | Search by tracking id. |
| 11 | Show the delivery log. |
| 12 | Save the log as CSV. It asks for a file path. |
| 13 | Generate a city from a seed and write the map and order files. |
| 14 | Choose the route method. `1` is nearest neighbour. `2` is 2-opt. Set this before dispatch. |
| 15 | Close a road. It asks for the two corner ids. |
| 16 | Open a road. It asks for the two corner ids. |
| 0 | Quit. |

After dispatch, the program prints both route costs, how long the ordering took, and the percentage saved. Sample sessions are in `docs/demo.md`.

Quit the console with menu `0`. Starting it again is the `./build/cli/delivery_cli` line. Rebuild only after the C++ changes.
