#!/usr/bin/env bash
# Download the Emscripten SDK into .tools/emsdk. Nothing is installed outside
# this project folder.
set -eu
cd "$(dirname "$0")/.."
mkdir -p .tools
if [ ! -d .tools/emsdk ]; then
    git clone --depth 1 --branch 4.0.11 https://github.com/emscripten-core/emsdk.git .tools/emsdk
fi
cd .tools/emsdk
./emsdk install 4.0.11
./emsdk activate 4.0.11
echo "Emscripten 4.0.11 is ready in .tools/emsdk"
