#include "tileforge/terrain.hpp"

#include <cstdint>
#include <vector>

#include "terrain/noise.hpp"

namespace tileforge {
namespace {

std::uint32_t estimate(const terrain_detail::World& world, const Tile& tile) {
  constexpr int kSamplesPerSide = 5;
  std::uint32_t cost = 0;
  for (int row = 0; row < kSamplesPerSide; ++row) {
    for (int col = 0; col < kSamplesPerSide; ++col) {
      const double x = tile.x * tile.size + (col + 0.5) * tile.size / kSamplesPerSide;
      const double y = tile.y * tile.size + (row + 0.5) * tile.size / kSamplesPerSide;
      const double field = world.mountains(x, y);
      cost += terrain_detail::kBaseLayers;
      for (int layer = 0; layer < terrain_detail::kMountainLayers; ++layer) {
        cost += terrain_detail::mountain_weight(field, layer) > 0.0;
      }
    }
  }
  return cost * tile.size * tile.size;
}

bool central(std::uint32_t index, std::uint32_t count) {
  const std::uint32_t margin = (count + 1) / 4;
  return index >= margin && index < count - margin;
}

}  // namespace

std::vector<Tile> plan_tiles(const RunConfig& config) {
  validate(config);
  const terrain_detail::World world(config);
  std::vector<Tile> tiles;
  tiles.reserve(config.tiles_x * config.tiles_y);
  for (std::uint32_t y = 0; y < config.tiles_y; ++y) {
    for (std::uint32_t x = 0; x < config.tiles_x; ++x) {
      const std::uint32_t index = y * config.tiles_x + x;
      const auto priority = central(x, config.tiles_x) && central(y, config.tiles_y)
                                ? TilePriority::High
                                : TilePriority::Normal;
      Tile tile{index, x, y, config.tile_size, 0, index, priority};
      tile.est_cost = estimate(world, tile);
      tiles.push_back(tile);
    }
  }
  return tiles;
}

}  // namespace tileforge
