# Content Collision Tools

CCT builds static Havok collision for LEGO Universe brick models. It reads the client's
authored box and sphere definitions directly from brickdb.zip. [COP2](https://github.com/LU-Rebuilt/cop2)
produces the matching NIF and inventory icon. Both use [lu-assets](https://github.com/LU-Rebuilt/lu-assets)
for decoding and placement.

**Experimental.** Generated files contain fixed rigid bodies with transformed primitive lists.
CCT checks the serialized result before publishing it. Original client assets also use MOPP
acceleration. CCT does not generate that bytecode. Native gameplay behavior and performance
still require testing.

## Build

Use Git, CMake 3.25+, a C++20 compiler and Python 3 for tests. On Windows use an x64
MSVC developer shell. The standalone build fetches pinned public dependencies.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

## Run

Supply a trusted LXF or LXFML file with rigid brick placements and an unpacked client.
The client directory or its res directory must contain brickdb.zip.

```sh
cct build Bench.lxf --client ./Client
cct build Bench.lxfml --client ./Client --output-dir generated --report bench.json --timings
cct inspect generated/Bench.hkx
```

The default output is a sibling HKX with the same basename. Use `--output path.hkx` to
choose the destination or `--output-dir DIR` to redirect the default filename.
Existing files require `--replace`. Both commands print JSON on success. Inspection counts
rigid bodies, boxes, spheres, MOPP trees, bytecode bytes and other shape types.

## Geometry

CCT composes each rigid part's bone with each local Collision frame. It preserves the
source origin and uses the box half-extents from XML. Connection fields, studs, tubes
and visual triangles do not contribute any additional geometry. A missing definition,
empty collision, unsupported primitive, flex part or invalid transform fails the job.
The shared XML reader uses COP2's 64 MiB input limit.

Each list takes up to 256 shapes, matching the eight 32-bit words in its enabled-child
mask. Additional fixed bodies use the same coordinate system. Source order determines
the split. This is an initial grouping policy. It differs from the original game's
partitioning. The convex radius is 0.0099 source units for boxes. The same margin is
added to authored sphere radii, as observed in a reference pair.

## Library

Link `cct::core` and include `cct/cct.h`. Pass byte spans to `cct::build(source, database)`.
The result owns its HKX buffer and statistics. `cct::inspect(bytes)` reads existing
collision. Failures throw exceptions. A parent project can supply a compatible
`lu_assets` target before adding this directory.

## Validation and license

The tests use synthetic brick data. They exercise rotated placements, authored sphere
and box definitions, connector exclusion, multi-body output, LXF and XML equivalence,
invalid inputs and overwrite protection. See [validation notes](VALIDATION.md).

Distributed under [AGPL-3.0](LICENSE). This project adapts the compound export
and readback approach from [COP2's collision archive](https://github.com/LU-Rebuilt/cop2/tree/4a49e45).
Build dependencies include lu-assets, zlib and pugixml. Retain their license notices
when distributing binaries. Supply your own game resources.
