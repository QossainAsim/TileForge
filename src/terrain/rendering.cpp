#include "tileforge/terrain.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <stdexcept>

#include "terrain/noise.hpp"

namespace tileforge {
namespace {

using terrain_detail::World;
using terrain_detail::lerp;
using terrain_detail::mountain_weight;
using terrain_detail::noise;

using Color = std::array<double, 3>;

struct ColorStop {
  double elevation;
  Color color;
};

constexpr ColorStop kPalette[] = {
    {-0.40, {8, 29, 58}},     // deep water
    {-0.06, {18, 77, 108}},
    {0.02, {53, 132, 141}},  // shallows
    {0.044, {193, 177, 123}}, // sand
    {0.070, {152, 158, 96}},
    {0.138, {62, 106, 65}},  // grass
    {0.220, {91, 124, 74}},
    {0.313, {125, 115, 102}}, // rock
    {0.402, {171, 165, 158}},
    {0.480, {245, 246, 241}}, // snow
};

Color color_at(double elevation) {
  if (elevation <= kPalette[0].elevation) return kPalette[0].color;
  for (std::size_t i = 1; i < std::size(kPalette); ++i) {
    const auto& low = kPalette[i - 1];
    const auto& high = kPalette[i];
    if (elevation <= high.elevation) {
      const double t = (elevation - low.elevation) / (high.elevation - low.elevation);
      return {lerp(low.color[0], high.color[0], t), lerp(low.color[1], high.color[1], t),
              lerp(low.color[2], high.color[2], t)};
    }
  }
  return kPalette[std::size(kPalette) - 1].color;
}

double height_at(const World& world, double px, double py, double mountain) {
  double x = 1.0 + px * world.scale;
  double y = 1.0 + py * world.scale;
  double dx = px / world.width - 0.5;
  double dy = py / world.height - 0.5;
  double height = 0.18 - 0.85 * (dx * dx + dy * dy) + 0.44 * mountain;
  double amplitude = 0.60;

  for (int layer = 0; layer < terrain_detail::kBaseLayers; ++layer) {
    height += amplitude * (noise(world.seed + 37U * layer, x, y) - 0.5);
    x *= 2.03;
    y *= 2.03;
    amplitude *= 0.52;
  }
  for (int layer = 0; layer < terrain_detail::kMountainLayers; ++layer) {
    const double weight = mountain_weight(mountain, layer);
    if (weight == 0.0) break;
    const double sample = noise(world.seed + 223U + 37U * layer, x, y);
    const double ridge = std::min(sample, 1.0 - sample);
    height += weight * amplitude * (ridge - 0.25);
    x *= 1.81;
    y *= 1.81;
    amplitude *= 0.69;
  }
  return height;
}

}  // namespace

Rgb render_tile(const RunConfig& config, const Tile& tile) {
  validate(config);
  if (tile.size != config.tile_size || tile.x >= config.tiles_x || tile.y >= config.tiles_y) {
    throw std::invalid_argument("tile lies outside the configured grid or has the wrong size");
  }
  const World world(config);
  Rgb rgb;
  rgb.reserve(tile.size * tile.size * 3);
  constexpr int kSamplesPerSide = 4;

  for (std::uint32_t row = 0; row < tile.size; ++row) {
    const double y = tile.y * tile.size + row;
    for (std::uint32_t col = 0; col < tile.size; ++col) {
      const double x = tile.x * tile.size + col;
      const double mountain = world.mountains(x + 0.5, y + 0.5);
      double elevation = 0.0;
      double slope = 0.0;

      // Subpixel samples smooth shorelines and give a slope for directional light.
      for (int sy = 0; sy < kSamplesPerSide; ++sy) {
        for (int sx = 0; sx < kSamplesPerSide; ++sx) {
          const double sample = height_at(world, x + (sx + 0.5) / kSamplesPerSide,
                                          y + (sy + 0.5) / kSamplesPerSide, mountain);
          elevation += sample;
          slope += (sx + sy - (kSamplesPerSide - 1)) * sample;
        }
      }
      elevation /= kSamplesPerSide * kSamplesPerSide;
      const double land = std::clamp((elevation - 0.03) / 0.08, 0.0, 1.0);
      const double light = 1.0 + land * std::clamp(slope * 2.1, -0.30, 0.30);
      for (const double channel : color_at(elevation)) {
        rgb.push_back(static_cast<std::uint8_t>(std::clamp(channel * light + 0.5, 0.0, 255.0)));
      }
    }
  }
  return rgb;
}

}  // namespace tileforge
