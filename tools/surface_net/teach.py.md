# teach.py

Trains a teacher: DINOv2 (ViT-L/14) with its last eight blocks and small heads, on the scans, the reviewed textures
and the stock textures whose names are plain. Then it judges every game picture. Reviewed textures marked `held`
and a tenth of the scans are kept out of training and measured.

```text
python teach.py <minutes> <out.pt> [--scans DIR] [--scan-list FILE] [--reviewed ZIP] [--stock ZIP] [--soft FILE]
                [--model dinov2_vitl14] [--batch-scans 24] [--batch-pictures 56] [--blocks 8] [--seed 5]
```

The default sizes want 32 GB on the graphics card; with 15 GB take `--model dinov2_vitb14 --batch-scans 10
--batch-pictures 22 --blocks 5`. Two teachers with other models and seeds are averaged by [`merge.py`](merge.py.md).

In: the scans and the two picture archives ([README](README.md)). Out: `<out.pt>`, the teacher, and `--soft`
(`/content/soft.pt`), its judgement of all game pictures. Downloads DINOv2 through torch.hub.

Exit codes: 0 done; 1 an error; 2 wrong arguments.
