# Frame rate (80 fps target)

The UI only redraws what changed, and both the redraw area and the colours are deliberately cut down:
- Bar segments are restyled one at a time, and only when their colour changes. Before, a change of any segment redrew the whole bar.
- Each value is drawn as one label per character with tabular digits, so a changing number redraws only the digits that moved.
- Style writes are skipped when nothing changed, because every write invalidates the widget.
- Number text is decimated to 20 Hz (`kValuePeriodMs`). Bars, colours and alarms follow every frame. The link time shows at 2 Hz.
- Styling is flat: square corners, 1 px frames, 2 bpp fonts and a 12-colour palette that is exact in RGB332.
- The firmware runs the UI loop and LVGL refresh at 12 ms and logs `ui: N fps redrawn, px/frame, us render/frame` every 5 s.
- On screen: Settings shows the last second's redraws, render time and pixels per redraw. Turn on **Show display frame rate on the status bar** to see `N FPS` next to the link state (saved with the layout). LVGL only redraws when something changed, so a still screen reads low; that is the redraw rate, not the panel scan rate (about 39 Hz on this board).

Measure it with `./build/dash_sim bench` (drive page, live data, a UI update every 12.5 ms). In the table, "Before" is the code as first merged:

| | Before | Now |
|---|---|---|
| Pixels redrawn per frame | 86,900 (22.6 %) | 7,700 (2.0 %) |
| Panel bus at 80 fps, 16 bpp | 13.9 MB/s | 1.2 MB/s |
| Panel bus at 80 fps, 8 bpp | 7.0 MB/s | 0.6 MB/s |
| LVGL draw CPU per frame (PC, relative) | 102 us | 23 us |

For a QSPI panel (about 40 MB/s at 80 MHz x 4 lines), the typical frame now uses about 3 % of the bus at 80 fps. A full-screen redraw such as a page swipe takes about 19 ms at 16 bpp and about 10 ms at 8 bpp. The 8 bpp build (`CONFIG_LV_COLOR_DEPTH_8`, or `-DDASH_COLOR8=ON` in the simulator) only saves bus bytes if the panel accepts RGB332. On the current Waveshare RGB board, the panel scans at about 39 Hz (16 MHz pixel clock), so it shows at most that many distinct frames, whatever LVGL renders.

