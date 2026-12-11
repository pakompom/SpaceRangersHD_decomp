#pragma once

#include "srhd/game/arcade/gai.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <string>
#include <unordered_map>

namespace srhd::game::arcade {

// LRU cache of decoded GAI frames, bounded by entry count and pixel bytes.
class GaiFrameCache {
 public:
  using Loader =
      std::function<bool(const std::string&, int, GaiFrameImage&)>;

  struct Stats {
    int hits = 0;
    int misses = 0;
    int evictions = 0;
  };

  explicit GaiFrameCache(std::size_t capacity = 64,
                         std::size_t max_bytes = 2u * 1024u * 1024u);

  void set_loader(Loader loader) { loader_ = std::move(loader); }
  // Returns a cached frame or loads it through the loader on a miss.
  bool get(const std::string& key, int index, GaiFrameImage& out);
  void clear();

  std::size_t size() const noexcept { return items_.size(); }
  std::size_t bytes() const noexcept { return bytes_; }
  const Stats& stats() const noexcept { return stats_; }

 private:
  struct Entry {
    std::string key;
    int index = 0;
    GaiFrameImage frame;
    std::size_t bytes = 0;
  };

  std::list<Entry> items_;  // most recently used at the front
  std::unordered_map<std::string, std::list<Entry>::iterator> entries_;
  Loader loader_;
  std::size_t capacity_ = 64;
  std::size_t max_bytes_ = 0;
  std::size_t bytes_ = 0;
  Stats stats_;
};

} // namespace srhd::game::arcade
