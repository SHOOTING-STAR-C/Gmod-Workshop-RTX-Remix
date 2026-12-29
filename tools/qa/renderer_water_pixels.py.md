# renderer_water_pixels.py

Run `python tools/qa/renderer_water_pixels.py <session directory>` after the
[Construct water probe](renderer_water_probe.lua.md). It reads the 1280 × 720
PNG captures with Pillow, prints JSON and writes no files. Exit 0 means all
three responses passed, 1 means a weak or misplaced response and 2 means
setup or input failure.

Compare equal 210 by 132 pixel regions at the left and right pressure points.
A pixel counts when any colour channel changes by more than 25 levels. At the
hit position require over 2,000 changed pixels, over three times that region's
baseline and over three times the count at the opposite position. These
bounds are calibrated for the fixed view in the probe. Check the pictures
and probe log as well. A model, HUD or altered field of view may interfere.
