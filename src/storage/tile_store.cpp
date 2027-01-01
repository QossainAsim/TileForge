#include "tileforge/tile_store.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>

#include <fcntl.h>
#include <unistd.h>

namespace tileforge {
namespace {

namespace fs = std::filesystem;

[[noreturn]] void fail(const char* operation, const fs::path& path) {
  const int error = errno;
  throw std::system_error(error, std::generic_category(), operation + (" " + path.string()));
}

class File {
 public:
  explicit File(int fd) : fd_(fd) {}
  File(const File&) = delete;
  File& operator=(const File&) = delete;
  ~File() {
    if (fd_ >= 0) ::close(fd_);
  }

  int get() const { return fd_; }

  void sync(const fs::path& path) const {
    while (::fsync(fd_) == -1) {
      if (errno != EINTR) fail("fsync", path);
    }
  }

  void close(const fs::path& path) {
    const int fd = fd_;
    fd_ = -1;
    if (::close(fd) == -1) fail("close", path);
  }

 private:
  int fd_;
};

std::uint64_t checksum(const Rgb& rgb) {
  std::uint64_t hash = 14695981039346656037ULL;
  for (const auto byte : rgb) hash = (hash ^ byte) * 1099511628211ULL;
  return hash;
}

void write_all(int fd, const void* data, std::size_t bytes, const fs::path& path) {
  auto next = static_cast<const unsigned char*>(data);
  while (bytes != 0) {
    const auto count = ::write(fd, next, bytes);
    if (count < 0 && errno == EINTR) continue;
    if (count < 0) fail("write", path);
    if (count == 0) {
      throw std::system_error(EIO, std::generic_category(), "short write " + path.string());
    }
    next += count;
    bytes -= count;
  }
}

class DiskTileStore final : public TileStore {
 public:
  explicit DiskTileStore(const RunConfig& config)
      : tmp_(config.run_dir / "tmp"),
        tiles_(config.run_dir / "tiles"),
        run_key_(run_key(config)),
        tile_size_(config.tile_size),
        tile_count_(config.tiles_x * config.tiles_y) {
    fs::create_directories(tmp_);
    fs::create_directories(tiles_);
  }

  void write_temp(const Tile& tile, std::uint32_t attempt, const Rgb& rgb) override {
    if (!valid_tile(tile) || attempt == 0 || rgb.size() != payload_size()) {
      throw std::system_error(EINVAL, std::generic_category(), "invalid tile, attempt or RGB size");
    }
    const auto path = temp_path(tile.id, attempt);
    const TileFileHeader header{kTileFileMagic, tile.id, tile.size, payload_size(), run_key_,
                                checksum(rgb)};
    File file(::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0666));
    if (file.get() == -1) fail("open", path);
    write_all(file.get(), &header, sizeof(header), path);
    write_all(file.get(), rgb.data(), rgb.size(), path);
    file.sync(path);
    file.close(path);
  }

  PublishResult publish(const Tile&, std::uint32_t) override {
    throw std::logic_error("not implemented");
  }

  std::vector<std::uint32_t> recover(const std::vector<Tile>&) override {
    throw std::logic_error("not implemented");
  }

  void assemble(const std::vector<Tile>&, const fs::path&) override {
    throw std::logic_error("not implemented");
  }

 private:
  std::uint32_t payload_size() const { return tile_size_ * tile_size_ * 3; }

  bool valid_tile(const Tile& tile) const {
    return tile.id < tile_count_ && tile.size == tile_size_;
  }

  fs::path temp_path(std::uint32_t id, std::uint32_t attempt) const {
    return tmp_ / (std::to_string(id) + "." + std::to_string(attempt) + ".part");
  }

  fs::path tmp_;
  fs::path tiles_;
  std::uint64_t run_key_;
  std::uint32_t tile_size_;
  std::uint32_t tile_count_;
};

}  // namespace

std::unique_ptr<TileStore> make_tile_store(const RunConfig& config) {
  validate(config);
  return std::make_unique<DiskTileStore>(config);
}

}  // namespace tileforge
