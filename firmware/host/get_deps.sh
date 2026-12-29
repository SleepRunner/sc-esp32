#!/bin/sh
# Downloads the libraries for the PC build and installs the Python tools.
set -e
cd "$(dirname "$0")"
mkdir -p deps
get() { [ -d "deps/$1" ] || git clone -q --depth 1 -b "$3" "$2" "deps/$1"; }
get lvgl https://github.com/lvgl/lvgl.git v9.3.0
get nghttp2 https://github.com/nghttp2/nghttp2.git v1.65.0
cd ../../tools
[ -d .venv ] || python3 -m venv .venv
.venv/bin/python -m pip --version >/dev/null 2>&1 && .venv/bin/python -m pip install -q -r requirements.txt || uv pip install -q --python .venv/bin/python -r requirements.txt
