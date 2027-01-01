#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "check.hpp"
#include "tileforge/terrain.hpp"

namespace {

std::uint64_t checksum(const tileforge::Rgb& rgb) {
  std::uint64_t hash = 14695981039346656037ULL;
  for (const std::uint8_t byte : rgb) hash = (hash ^ byte) * 1099511628211ULL;
  return hash;
}

void check_determinism_and_seams() {
  tileforge::RunConfig config;
  config.seed = 73;
  config.tiles_x = 1;
  config.tiles_y = 1;
  config.tile_size = 64;
  const auto tile = tileforge::plan_tiles(config).front();
  const auto rgb = tileforge::render_tile(config, tile);
  CHECK(rgb.size() == 64 * 64 * 3);
  CHECK(rgb == tileforge::render_tile(config, tile));
  CHECK(checksum(rgb) == 2716446704984063016ULL);

  auto changed = config;
  changed.workers = 1;
  changed.policy = tileforge::Policy::Sjf;
  CHECK(rgb == tileforge::render_tile(changed, tile));
  changed.seed++;
  CHECK(rgb != tileforge::render_tile(changed, tile));

  config.tiles_x = 2;
  config.tiles_y = 2;
  config.tile_size = 32;
  for (const auto& part : tileforge::plan_tiles(config)) {
    const auto small = tileforge::render_tile(config, part);
    for (std::uint32_t row = 0; row < part.size; ++row) {
      const auto small_row = small.begin() + row * 32 * 3;
      const auto big_row = rgb.begin() + ((part.y * 32 + row) * 64 + part.x * 32) * 3;
      CHECK(std::equal(small_row, small_row + 32 * 3, big_row));
    }
  }
}

double median_time_ms(const tileforge::RunConfig& config, const tileforge::Tile& tile) {
  std::vector<double> times;
  for (int repeat = 0; repeat < 3; ++repeat) {
    const auto start = std::chrono::steady_clock::now();
    const auto rgb = tileforge::render_tile(config, tile);
    const auto elapsed = std::chrono::steady_clock::now() - start;
    CHECK(rgb.size() == tile.size * tile.size * 3);
    times.push_back(std::chrono::duration<double, std::milli>(elapsed).count());
  }
  std::sort(times.begin(), times.end());
  return times[1];
}

void report_cost_vs_time() {
  const tileforge::RunConfig config;
  const auto tiles = tileforge::plan_tiles(config);
  const auto [cheap, expensive] = std::minmax_element(tiles.begin(), tiles.end(),
      [](const tileforge::Tile& a, const tileforge::Tile& b) { return a.est_cost < b.est_cost; });
  CHECK(cheap->est_cost < expensive->est_cost);
  const double cheap_ms = median_time_ms(config, *cheap);
  const double expensive_ms = median_time_ms(config, *expensive);
  std::printf("128px tiles, median of three: cost %u = %.2f ms; cost %u = %.2f ms (%s)\n",
              cheap->est_cost, cheap_ms, expensive->est_cost, expensive_ms,
              expensive_ms > cheap_ms ? "higher cost took longer" : "timing order varied");
}

}  // namespace

int main() {
  check_determinism_and_seams();
  report_cost_vs_time();
}
