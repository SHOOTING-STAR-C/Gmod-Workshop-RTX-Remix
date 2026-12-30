# export.py

Turns a trained network into `rtx_surface_net.dat`, the file the converter reads (layout in `surface_net.cpp`):
the game textures' statistics folded into the weights, 8 bits, a scale and a bias for every output, the answer
for a fixed test picture, and a CRC.

```text
python export.py <net.pt> <rtx_surface_net.dat>
```

In: the `.pt` of [`student.py`](student.py.md). Out: the `.dat`. Runs on the processor.

Exit codes: 0 done; 1 an error; 2 wrong arguments.
