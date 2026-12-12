#!/usr/bin/env bash
# Downloads pinned CMake and doctest archives into this project only.
# Does not call the system package manager and does not write outside the repo.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"

cmake_version="4.5.1"
cmake_sha="83b71181fb62b4fe8f26067a9321448572e7a43bd04ff6c7f54a24c33698f16d"
cmake_url="https://github.com/Kitware/CMake/releases/download/v${cmake_version}/cmake-${cmake_version}-linux-x86_64.tar.gz"

doctest_version="2.5.3"
doctest_sha="eb4a39729d091e43d4d593888bf4d145ee9a0f0e13f7404484b6f2fb60d5d50f"
doctest_url="https://github.com/doctest/doctest/releases/download/v${doctest_version}/doctest-v${doctest_version}.tar.gz"

cache="${root}/.tools/cache"
mkdir -p "$cache" "${root}/third_party/doctest"

download() {
    local url="$1"
    local dest="$2"
    local sha="$3"
    if [[ -f "$dest" ]]; then
        if echo "${sha}  ${dest}" | sha256sum -c - >/dev/null 2>&1; then
            echo "already present: ${dest}"
            return
        fi
        echo "checksum mismatch, downloading again: ${dest}"
        rm -f "$dest"
    fi
    echo "downloading ${url}"
    curl -fL --retry 3 --output "$dest" "$url"
    echo "${sha}  ${dest}" | sha256sum -c -
}

cmake_archive="${cache}/cmake-${cmake_version}-linux-x86_64.tar.gz"
doctest_archive="${cache}/doctest-v${doctest_version}.tar.gz"

download "$cmake_url" "$cmake_archive" "$cmake_sha"
download "$doctest_url" "$doctest_archive" "$doctest_sha"

cmake_dir="${root}/.tools/cmake-${cmake_version}-linux-x86_64"
if [[ ! -x "${cmake_dir}/bin/cmake" ]]; then
    tar -xzf "$cmake_archive" -C "${root}/.tools"
fi
ln -sfn "cmake-${cmake_version}-linux-x86_64" "${root}/.tools/cmake"

header_path="$(tar -tzf "$doctest_archive" | grep -E '(^|/)doctest/doctest\.h$' | head -n 1)"
if [[ -z "$header_path" ]]; then
    echo "doctest.h was not inside the doctest archive" >&2
    exit 1
fi
tar -xOzf "$doctest_archive" "$header_path" > "${root}/third_party/doctest/doctest.h"

if ! grep -q "DOCTEST_VERSION_MAJOR 2" "${root}/third_party/doctest/doctest.h"; then
    echo "extracted file does not look like doctest" >&2
    exit 1
fi

echo "CMake: ${root}/.tools/cmake/bin/cmake"
"${root}/.tools/cmake/bin/cmake" --version
echo "doctest header: ${root}/third_party/doctest/doctest.h"
