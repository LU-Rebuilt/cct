#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace cct {
using Bytes = std::span<const std::uint8_t>;
struct Stats {
    std::size_t bodies{}, boxes{}, spheres{}, trees{}, code_bytes{}, other_shapes{};
};
struct Result {
    std::vector<std::uint8_t> hkx;
    Stats stats;
    std::size_t parts{};
};
// Trusted LXF or LXFML and client res/brickdb.zip. Throws on incomplete conversion.
Result build(Bytes source, Bytes database);
Stats inspect(Bytes hkx);
}
