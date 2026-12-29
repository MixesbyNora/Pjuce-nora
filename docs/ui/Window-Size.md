# Window size

**Status:** live (2026-12-29).

The owner wanted a resizable window before release: with both fold-out panels it is 1,056
pixels tall, too much for many laptops.

## What it does

- **Drag the bottom right corner** for 50 to 150 %. The shape is fixed, and a host that
  resizes plugin windows from its own frame works too. Double-click the corner for 100 %.
- **The size belongs to the computer, not the session,** so a laptop and a studio screen each
  keep their own. Every window opens at the size last picked. It is in
  `Beyond Analog/<plugin>.settings` in the user's application data (on the Mac in
  `~/Library/Application Support`), apart for Lumiere and Lumiere Dev.
- **It stays on the screen:** when a fold-out panel would make the window larger than the screen
  has room for (90 pixels of its height are left for the host's own bars), it is shown smaller. That is
  worked out again when the window moves to another screen. The size
  picked is kept and comes back when the panel closes.

These are Claude's choices; the owner asked only for a resizable window.

## How it works

- [PluginEditor](../../source/PluginEditor.cpp) lays everything out at 100 % and gives each child
  the same scaling transform. Nothing in the panel knows about it, and the numbers in
  `panel-layout.json` hold at every size.
- A host may insist on a window of another shape. Then the panel is as large as fits, in the
  middle.
- [WindowSize.h](../../source/WindowSize.h) has the limits and the settings file.

**Why the art is scaled once and kept** ([PanelArt.cpp](../../source/PanelArt.cpp)): macOS joins
everything that changes into one rectangle, so with the meters moving nearly the whole panel is
redrawn 30 times a second. Scaling the pictures at each redraw took 25 ms at 125 %, against 0.7 ms at
100 %. Now each picture with a fixed place is scaled when first needed, starting at the same fraction of
a pixel as its place on the screen, and drawn pixel for pixel: 1 ms.

| Window's own CPU, Debug build, meters moving | 75 % | 100 % | 110 % | 125 % |
|---|---:|---:|---:|---:|
| Front panel | 13.4 % | 13.4 % | 13.3 % | 13.4 % |
| Both fold-outs | 14.9 % | 15.5 % | 17.1 % | 17.1 % at 117 %, the most that fits |

- The art is made for 200 %, so every size is sharp on an ordinary screen. On a high-density
  screen it is enlarged a little above 100 %.
- The Visualizer's traces, pop-ups and the needle move, so they are still scaled as they are drawn.

While the corner is dragged, each new size takes 11 to 23 ms to draw (up to 37 ms with both
fold-outs, all in a Debug build). Only the sizes on show are kept.

**Not tried:** two screens of different size, a high-density screen, Windows, and a host that
restores a window size of its own: that would count as a size picked.

Tests: [WindowSizeTests.cpp](../../tests/WindowSizeTests.cpp).
