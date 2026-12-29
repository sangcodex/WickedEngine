#!/bin/bash
set -euo pipefail
source_dir="$(cd "$(dirname "$0")" && pwd)"
engine="$(cd "${1:?pass the engine checkout}" && pwd)/WickedEngine"
libs="$(cd "${2:?pass the Release products directory}" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$work"
xcrun clang++ -std=gnu++20 -fno-rtti -DNDEBUG -O1 -mmacosx-version-min=26.0 \
    -Wall -Wextra -Werror -isystem "$engine" -isystem "$engine/Utility/metal" \
    "$source_dir/check.cpp" "$libs/libWickedEngine_MacOS.a" -o check \
    -framework Metal -framework MetalKit -framework Foundation -framework AppKit \
    -framework QuartzCore -framework GameController -framework CoreAudio \
    -framework AudioToolbox -framework CoreGraphics -framework AVFoundation \
    -framework CoreVideo -framework IOKit -framework CoreMedia \
    -framework UniformTypeIdentifiers -framework CoreHaptics
./check
