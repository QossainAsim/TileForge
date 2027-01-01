#include <algorithm>
#include <cstdint>

#include "check.hpp"
#include "tileforge/terrain.hpp"

int main() {
  using namespace tileforge;
  RunConfig config;
  config.tiles_x = 7;
  config.tiles_y = 5;
  const auto tiles = plan_tiles(config);
  CHECK(tiles.size() == 35);
  for (std::uint32_t id = 0; id < tiles.size(); ++id) {
    const auto& tile = tiles[id];
    CHECK(tile.id == id);
    CHECK(tile.x == id % config.tiles_x);
    CHECK(tile.y == id / config.tiles_x);
    CHECK(tile.size == config.tile_size);
    CHECK(tile.arrival_seq == id);
    CHECK(tile.est_cost > 0);
  }
  CHECK(tiles.front().priority == TilePriority::Normal);
  CHECK(tiles[2 * config.tiles_x + 3].priority == TilePriority::High);
  const auto [low, high] = std::minmax_element(tiles.begin(), tiles.end(),
      [](const Tile& a, const Tile& b) { return a.est_cost < b.est_cost; });
  CHECK(low->est_cost < high->est_cost);

  config.tiles_x = 1;
  config.tiles_y = 1;
  const auto single = plan_tiles(config);
  CHECK(single.size() == 1);
  CHECK(single.front().priority == TilePriority::High);
}
