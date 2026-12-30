# student.py

Trains the small network that ships, from the scans (measured) and from the teachers' judgement of the game
textures. Prints measurements on the held-out pictures every 200 seconds, and a line per family at the end.

```text
python student.py <minutes> <out.pt> [24,32,64,112,160] [--soft FILE] [--scans DIR] [--reviewed ZIP] ...
                  [--depths 1,2,3,4] [--batch-scans 96] [--batch-pictures 160] [--rate 0.004] [--seed 6]
```

In: the scans, both picture archives and `soft.pt` of [`teach.py`](teach.py.md), from the same inputs in the same
order. Out: `<out.pt>`, saved as it goes. The optional third argument is the channels of the five levels,
`--depths` the blocks of the four lower ones. With 15 GB on the graphics card: `--batch-scans 28 --batch-pictures 56 --rate 0.0035`.

Exit codes: 0 done; 1 an error; 2 wrong arguments.
