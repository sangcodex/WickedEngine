# ComboBox filter regression

This standalone macOS check drives the engine's ComboBox through GUI updates. It supplies mouse and text input in memory. The test uses the 30 English labels from the editor's New menu at 501a756, with a different userdata value for each original item.

## Run

Build the engine in the checkout you want to test. Keep this directory in a separate location so both runs use the same driver.

```sh
cd /path/to/WickedEngine
xcodebuild -project WickedEngine/WickedEngine.xcodeproj -scheme WickedEngine_MacOS \
  -configuration Release -destination 'platform=macOS,arch=arm64' \
  -derivedDataPath "$PWD/out" CODE_SIGNING_ALLOWED=NO build
bash /path/to/combo-scroll-check/run.sh "$PWD" "$PWD/out/Build/Products/Release"
```

The driver exits with status 1 if a selection differs in index, label or userdata.

| Action | 501a756 | Fixed |
| --- | --- | --- |
| Type e, scroll to the bottom and select the last row | Sprite (24) | Spline (29) |
| Type e, drag to the bottom and select the last row | Sprite (24) | Spline (29) |
| Hover over the scrollbar, type light and click the first match | No selection | Point Light (3) |
| Type spline near the bottom edge and click the row above the control | No selection | Spline (29) |

## Rendered last page

The captures below come from a separate offscreen Metal run of the same control. The renderer uses the editor labels with their icon suffixes and the dark and bright theme colors. Each capture shows the wheel at the bottom with the last row hovered.

| Before | After |
| --- | --- |
| ![Dark theme ending at Sprite](before-dark.png) | ![Dark theme ending at Spline](after-dark.png) |
| ![Bright theme ending at Sprite](before-light.png) | ![Bright theme ending at Spline](after-light.png) |
