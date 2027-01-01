#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "tileforge/types.hpp"

namespace tileforge::terrain_detail {

inline double lerp(double a, double b, double t) {
  return a + (b - a) * t;
}

inline double fade(double t) {
  return t * t * (3.0 - 2.0 * t);
}

inline double lattice(std::uint64_t seed, std::uint64_t x, std::uint64_t y) {
  std::uint64_t h = seed ^ (x * 0x9e3779b97f4a7c15ULL) ^ (y * 0xd1b54a32d192ed03ULL);
  h ^= h >> 30;
  h *= 0xbf58476d1ce4e5b9ULL;
  h ^= h >> 27;
  h *= 0x94d049bb133111ebULL;
  h ^= h >> 31;
  return static_cast<double>(h >> 40) / 16777216.0;
}

inline double noise(std::uint64_t seed, double x, double y) {
  const double left = std::floor(x);
  const double top = std::floor(y);
  const auto i = static_cast<std::uint64_t>(left);
  const auto j = static_cast<std::uint64_t>(top);
  const double u = fade(x - left);
  const double v = fade(y - top);
  return lerp(lerp(lattice(seed, i, j), lattice(seed, i + 1, j), u),
              lerp(lattice(seed, i, j + 1), lattice(seed, i + 1, j + 1), u), v);
}

struct World {
  explicit World(const RunConfig& config)
      : seed(config.seed),
        width(config.tiles_x * config.tile_size),
        height(config.tiles_y * config.tile_size),
        scale(8.0 / std::max(width, height)) {}

  double mountains(double x, double y) const {
    return noise(seed ^ 0x333daf18ULL, 2.0 + x * scale * 0.41,
                 1.0 + y * scale * 0.41) - 0.40;
  }

  std::uint64_t seed;
  double width;
  double height;
  double scale;
};

inline constexpr int kBaseLayers = 4;
inline constexpr int kMountainLayers = 5;

inline double mountain_weight(double field, int layer) {
  return std::clamp((field - 0.075 * layer) / 0.12, 0.0, 1.0);
}

}  // namespace tileforge::terrain_detail
