# tools/surface_net

Trains the small network that says what a game texture is made of
([ADR 0673](../../docs/decisions/0673-a-small-network-judges-pictures.md)).

## Order

1. [`scans.py`](scans.py.md): fetch the CC0 material scans (about 13 minutes).
2. [`teach.py`](teach.py.md): train the teacher and let it judge the game pictures (about 16 minutes).
3. [`student.py`](student.py.md): train the small network (about 30 minutes).
4. [`export.py`](export.py.md): write `rtx_surface_net.dat`.
5. [`judge.py`](judge.py.md): export and see what the exported network says of the reviewed textures.

[`common.py`](common.py.md) holds what steps 2 and 3 share. It runs on Google Colab; a T4 is enough. The default
paths are under `/content`. Keep the scripts together in one folder.

## The picture archives

Two zip files, each with `index.json` and `<number>.jpg` pictures of 256x256. The index maps a number to:

- reviewed textures (`corpus256.zip`): `{cls, map, held, mat, tex, prop, shader, world, see, w, h}`. `held` is
  true for pictures of the maps kept out of training; hold out whole maps.
- stock textures (`stock256.zip`): `{tex, mat, cls, frm, prop, bump, world, w, h}`.

The pictures are not in this repository because they are game content.

## Licences

The scans of ambientCG and Poly Haven are CC0. DINOv2 is Apache-2.0.
