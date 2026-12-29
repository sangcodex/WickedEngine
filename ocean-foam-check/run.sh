#!/bin/bash
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/.." && pwd)
libs=$(cd "${1:?Pass the Xcode Release products directory}" && pwd)
engine="$root/WickedEngine"
work=$(mktemp -d)
echo "Output in $work"
cd "$work"

mkdir stock fixed
git -C "$root" show 501a7569fcfd1d5b812e37a4a2987273c6c9e257:WickedEngine/shaders/oceanSurfacePS.hlsl > stock/oceanSurfacePS.hlsl
cp "$engine/shaders/oceanSurfacePS.hlsl" fixed/
ln -s "$libs/libdxcompiler.dylib" "$libs/libmetalirconverter.dylib" .

clang++ -std=gnu++20 -mmacosx-version-min=26.0 -O1 "$here/metal.cpp" -o check \
    -I"$engine" -isystem "$engine/Utility/metal" -L"$libs" -lWickedEngine_MacOS -Wl,-rpath,"$libs" \
    -framework Metal -framework MetalKit -framework Foundation -framework AppKit -framework QuartzCore \
    -framework GameController -framework CoreAudio -framework AudioToolbox -framework CoreGraphics \
    -framework AVFoundation -framework CoreVideo -framework IOKit -framework CoreMedia \
    -framework UniformTypeIdentifiers -framework CoreHaptics

./check "$engine/shaders" stock
./check "$engine/shaders" fixed
python3 "$here/check.py"
