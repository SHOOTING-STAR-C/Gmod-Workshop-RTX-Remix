# teach.py

Trains the teacher: DINOv2 ViT-B/14 with its last five blocks and small heads, on the scans, the reviewed textures
and the stock textures whose names are plain. Then it judges every game picture. Reviewed textures marked `held`
and a tenth of the scans are kept out of training and measured.

```text
python teach.py <minutes> <out.pt> [--scans DIR] [--scan-list FILE] [--reviewed ZIP] [--stock ZIP] [--soft FILE]
```

In: the scans and the two picture archives ([README](README.md)). Out: `<out.pt>`, the teacher, and `--soft`
(`/content/soft.pt`), its judgement of all game pictures. Downloads DINOv2 through torch.hub.

Exit codes: 0 done; 1 an error; 2 wrong arguments.
