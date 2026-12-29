# renderer_menu_pixels.py

Run `python tools/qa/renderer_menu_pixels.py <session-directory>` after
[renderer_switch_probe.lua](renderer_switch_probe.lua.md). The script needs Pillow.
It reads the first five PNGs, prints the measurements as JSON and writes no files.
Pass individual open-menu PNGs instead for a targeted comparison.

Use the standard light Sandbox skin, default divider positions and Construction
Props at 1280 × 720, or the same layout with GUI Scaler at 3840 × 2160. The tool
page must be at least 40% light. At least 2% of horizontal pixel pairs must have
a luminance difference of 70 or more in the text and 36 or more in the props.
These limits distinguish the empty panels on the broken build from the readable
pages in the [Agency test](../../docs/handover/agency-sm3-report.md).

Exit 0 means all captures passed, 1 means a visual check failed and 2 means the
input or setup could not be checked. A failure calls for looking at the screenshot.
This test measures contrast in known regions. It cannot read the words or verify
the world outside the menu.

For a populated console use `--console X Y WIDTH HEIGHT` before individual PNG
paths. Pick a region inside the output pane, away from the title and input
bar. In the 4K field layout the values were `1218 98 2042 1372`. At least 55%
of that region must be in one narrow dark luminance band and at least 0.1%
must contain bright pixels. This catches a missing backdrop even when all
the letters are still present. Use the standard dark console with several
lines of output. Custom themes, a cleared console and other panel positions
need separate inspection.
