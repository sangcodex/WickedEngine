# Ocean foam coverage on Metal

Reproduces the [half-coverage case described by srktnc](https://github.com/turanszkij/WickedEngine/issues/1638#issuecomment-8098773300). The left and right panels differ only in water RGB, red on the left and blue on the right. Water opacity is zero with refraction enabled.

![The original shader above leaves red and blue halos. The proposed shader below gives both shores the same foam.](comparison.png)

The top row uses 501a756. The bottom row uses the shader checked out alongside this test. This is an offscreen test on synthetic terrain. It isolates the foam mask and lighting from the rest of the ocean simulation, including reflections and postprocessing.

## Run

Run from the root of this branch with the history through 501a756 available. I used Apple Silicon, macOS 27.0.1, Xcode and Python 3 with NumPy.

```sh
xcodebuild -project WickedEngine/WickedEngine.xcodeproj -scheme WickedEngine_MacOS \
    -configuration Release -destination 'platform=macOS,arch=arm64' \
    -derivedDataPath "$PWD/DerivedData" CODE_SIGNING_ALLOWED=NO
bash ocean-foam-check/run.sh "$PWD/DerivedData/Build/Products/Release"
```

The Release directory needs the engine archive and both compiler libraries, `libdxcompiler.dylib` and `libmetalirconverter.dylib`. The script prints the temporary output directory. Run this optional command there to extract the image above.

```sh
ffmpeg -f rawvideo -pix_fmt rgb24 -s 768x448 -r 12 -i panels.rgb -ss 1 -frames:v 1 comparison.png
```

## Checks

- The test compiles the actual blend block from each ocean shader with the engine's `lightingHF.hlsli` and executes it on Metal. It sweeps 257 mask values, 257 refraction weights, three shoreline depths, two water colors and both lighting modes. The reference composites foam over refracted water once. It also checks the original endpoints and the unlit path.
- A pixel shader takes the original procedural mask from each version, renders 32 pairs of moving shorelines, and stores the mask in the fourth channel. The test compares the half-float targets before conversion to sRGB.
- On an M5 Max, 887,256 of 1,112,768 partially covered pairs differed on the original. All of those pairs matched on the patch. 176 pairs at zero recorded coverage differed by at most one half-float step in both versions. Every zero and full mask sample matched the original at its own coordinate.

This harness lives on the fork only. Prepared with Codex.
