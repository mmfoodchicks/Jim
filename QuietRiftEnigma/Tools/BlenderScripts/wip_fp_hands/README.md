# First-person hands: parked work (22 December 2026)

Paused because code comes first. Nothing in the game uses these files yet.

- `hand_base.blend`: base hand from Blender Studio's Human Base Meshes (CC0).
- `glove.py`, `bake_glove.py`: work glove (folds, seams, stitches, strap) and its textures. `RES=2048 AO=48 THR=2 TEX=<dir> python bake_glove.py`, about 40 s.
- `bake_sleeve.py`: canvas sleeve, +Z from wrist to elbow, about 60 s.
- `rig.py`, `pose.py`, `grips.py`: finger bones, closing fingers on a shape until they touch it, and each grip.
- `holds.py`, `t_holds.py`: where every weapon sits in front of the eye, both hands on it, elbows from real arm lengths. `python t_holds.py -- carbine axe` renders the player's view.
- `fpv.py`: the game's camera and coordinate rules, offline.

The scripts expect `hand_base.blend` at the path in `glove.SRC`; change that line first.

Left to do: fist, pinch, open palm, bowstring and reach shapes; export one static mesh per
shape plus the sleeve; the C++ component that places them each frame (two-bone elbow,
mirrored for left-handed play); `FOLDER_TO_BUCKET` entry `fp_hands` -> `FPHands` in both
pipeline scripts; a credit line for the base hand in `ART_CREDITS.md`.
