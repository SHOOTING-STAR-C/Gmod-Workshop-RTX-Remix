# 0673. A small network judges what names do not say

The user, 2026-12-30: "I like the idea of using some model to predict. Ideally the smoothness, metallicity etc... maps should be
looking good, avoid incorrect assignment, a null assignment is better than incorrect assignment, avoid making everything look
glossy", and to train on Google Colab rather than on their PC. Belongs to [ADR 0672](0672-surface-pbr-from-names-and-pictures.md).

## The gap

Checked against the project's reviewed remasters (8,900 textures), the names alone name the substance right for 54 % of map
textures and nearly right for 8 %, say nothing for 28 % and are wrong for 10 %.

## Decision

- **Training data:** @@SCANS@@ CC0 material scans (ambientCG, Poly Haven) with measured roughness, metal and relief, made to look like game
  textures (light painted in, block compression, colour shifts, sheets of several substances); the reviewed textures, of which five
  whole maps are held out; the stock textures of the game where the name is plain. Pictures and scans stay out of this repository.
- **Teacher and student:** a large vision model (DINOv2 ViT-B/14, Apache-2.0) with its last blocks trained on that, then a small
  plain convolutional network (@@WEIGHTS@@ weights) that learns from the scans and from the teacher's judgement of @@PICTURES@@ game
  textures. Trained alone, the small one named 35 % of the held-out textures right; the teacher @@TEACHER@@, the student @@STUDENT@@.
- **It sees** a texture at 256 x 256 and says for each spot of a 128 x 128 grid how likely each of 18 families is, how metallic and
  rough it is and how sure it is; the statistics of its layers are those of game textures, not of scans.
- **It never decides alone.** `Decide()` in `surface_net.cpp` weighs it against the names by how often each kind of name was
  right. Without a name it needs 70 to 90 % (metal most) to be believed; against a weak word it can turn the claim to nothing or, when
  very sure, to its own; it never turns a plain word into metal.
- **It runs on the processor**, on the converter's threads, in our own code (AVX2 or SSE, no library): @@MS@@ ms a texture. The weights
  are 8-bit numbers in `data_static/rtx_surface_net.dat` (checked by length and CRC); without the file the names decide alone.
- The scripts are in `tools/surface_net/`; retraining needs the reviewed remasters, which only the maintainer has.

## Not chosen

ONNX Runtime or DirectML (15 to 200 MB more to ship, a driver to depend on); running the vision model itself in the game (350 MB);
an upscaler's published normal and roughness models (they take brightness for smoothness: correlation 0.95, everything bright shines).

## Measured

@@NETNUMBERS@@
