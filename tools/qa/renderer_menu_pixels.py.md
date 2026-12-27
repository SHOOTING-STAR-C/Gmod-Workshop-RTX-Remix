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
