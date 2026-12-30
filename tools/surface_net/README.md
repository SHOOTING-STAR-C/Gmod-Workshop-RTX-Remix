# tools/surface_net

Trains the small network that says what a game texture is made of
([ADR 0673](../../docs/decisions/0673-a-small-network-judges-pictures.md)).

## Order

1. [`scans.py`](scans.py.md): fetch the CC0 material scans (about 13 minutes).
2. [`teach.py`](teach.py.md): train two teachers with other models and seeds, and let them judge the game pictures (20 minutes each).
3. [`merge.py`](merge.py.md): one judgement out of the two.
4. [`student.py`](student.py.md): train the small network (about 40 minutes).
5. [`export.py`](export.py.md): write `rtx_surface_net.dat`.
6. [`judge.py`](judge.py.md): export and see what the exported network says of the reviewed textures.
7. [`weigh.py`](weigh.py.md): fit how much the picture counts against the names (the struct `Weighing` in the converter).

[`common.py`](common.py.md) holds what the steps share. It wants a graphics card with 32 GB (an A100: the times above);
with smaller batches 15 GB are enough. It runs on a rented machine or on Google Colab, never needs the game, and its default
paths are under `/content`. Keep the scripts together in one folder.

## The picture archives

Two zip files, each with `index.json` and `<number>.jpg` pictures of 256x256. The index maps a number to:

- reviewed textures (`corpus256.zip`): `{cls, map, held, mat, tex, prop, shader, world, see, w, h}`. `held` is
  true for pictures of the maps kept out of training; hold out whole maps.
- stock textures (`stock256.zip`): `{tex, mat, cls, frm, prop, bump, world, w, h}`.

The pictures are not in this repository because they are game content.

## Licences

The scans of ambientCG and Poly Haven are CC0. DINOv2 is Apache-2.0.
