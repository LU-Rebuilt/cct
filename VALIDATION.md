# Collision validation

The Windows x64 Release build passed the synthetic tests and successfully converted
16 multi-part architectural models and 760 original property models. Every output
passed structural and primitive readback. The reference comparisons show that CCT
preserves most original primitive placements but generates more shapes overall.

## Serialized output

CCT verifies a 32-bit Havok 7.1.0-r1 packfile, an active system, fixed rigid bodies,
compound bounds, child counts, transforms, radii and box half-extents. All 16
architectural inputs used authored collision across 164 part designs. The generated
files contained 18,154 boxes and nine spheres. The largest had 5,521 boxes.

## Reference comparison

All 760 original files opened in the inspector. Counts of both boxes and spheres
agreed for 367 of the 760 pairs. Matching counts alone cannot establish matching geometry.

In the 137-model subset examined in detail, the originals contained 18,947 boxes
and one sphere. CCT produced 21,611
boxes and 15 spheres from the corresponding model sources and a local client database.
Primitive counts agreed for 86 files. The original files had 1,658 MOPP trees.
The generated files contained 186 unaccelerated bodies.

A separate comparison composed body and child transforms, matched shapes by model
and half-extents rounded to four decimals, then selected the nearest remaining center.
18,940 of 18,948 reference primitives matched by dimensions and center within 0.001
source units. Eight differed in dimensions. Overlapping shapes can make nearest-center
pairing ambiguous. The comparison does not demonstrate identical collision response.

## Native acceptance

Use a disposable client and a pre-built model with a doorway. Keep the NIF and LOT
constant while swapping an open doorway HKX, a blocked version and an absent file.
Check steps, walls, rotation, placement, retrieval, persistence and a second player.
Check server movement separately. Measure large models before enabling them for players.

## Evidence and limits

Local source and collision pairs, a client brick database and generated test fixtures
were used. No game data is distributed. The reference corpus does not establish why
some primitives differ. No MOPP generation, runtime acceptance or server compatibility
is claimed.
