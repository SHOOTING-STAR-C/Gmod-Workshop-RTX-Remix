# scans.py

Fetches the CC0 material scans of ambientCG and Poly Haven at 1K and keeps each as a 512x512x7 byte array:
colour (3), slopes of the DirectX normal map (2), roughness, metal.

```text
python scans.py [--scans /content/cc0] [--scan-list /content/cc0.json]
```

In: the two sites' public APIs. Out: `<scans>/<name>.npy` and the list of scans kept (name, categories, kind,
which maps it has). An asset without the maps or one that fails is left out; the first failures are printed.

Exit codes: 0 done; 1 an error; 2 wrong arguments.
