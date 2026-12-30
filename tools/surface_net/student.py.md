# student.py

Trains the small network that ships, from the scans (measured) and from the teacher's judgement of the game
textures. Prints measurements on the held-out pictures every 200 seconds, and a line per family at the end.

```text
python student.py <minutes> <out.pt> [24,32,64,112,160] [--soft FILE] [--scans DIR] [--reviewed ZIP] ...
```

In: the scans, both picture archives and `soft.pt` of [`teach.py`](teach.py.md), from the same inputs in the same
order. Out: `<out.pt>`, saved as it goes. The optional third argument is the channels of the five levels;
the depths of the levels are set in `main()`.

Exit codes: 0 done; 1 an error; 2 wrong arguments.
