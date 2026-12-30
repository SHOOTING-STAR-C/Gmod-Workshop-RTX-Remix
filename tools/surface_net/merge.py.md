# merge.py

Averages the judgements of two teachers ([`teach.py`](teach.py.md) with two models or seeds) into the one the student
learns from. Two that agree are right more often than either; where they differ about roughness the result is less sure.

```
python merge.py softA.pt softB.pt soft.pt
```

Reads two files `teach.py --soft` wrote, writes the third argument and prints how often each and both name the held-out
game pictures right. Needs PyTorch. Exit code 0, or a Python error.
