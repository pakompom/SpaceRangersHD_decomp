#pragma once

#include "srhd/game/arcade/gai_compose.hpp"

#include <cstddef>
#include <functional>
#include <list>
#include <string>
#include <unordered_map>

namespace srhd::game::arcade {

// LRU cache of decoded base .gi images keyed by package, path and GAI bounds.
class GaiBaseCache {
 public:
  using Loader =
      std::function<bool(const std::string&, GaiComposeBase&)>;

  struct Stats {
    int hits = 0;
    int misses = 0;
    int evictions = 0;
  };

  explicit GaiBaseCache(std::size_t capacity = 8,
                        std::size_t max_bytes = 16u * 1024u * 1024u);

  void set_loader(Loader loader) { loader_ = std::move(loader); }
  bool get(const std::string& key, GaiComposeBase& out);
  void clear();

  std::size_t size() const noexcept { return items_.size(); }
  std::size_t bytes() const noexcept { return bytes_; }
  const Stats& stats() const noexcept { return stats_; }

 private:
  struct Entry {
    std::string key;
    GaiComposeBase base;
    std::size_t bytes = 0;
  };

  std::list<Entry> items_;
  std::unordered_map<std::string, std::list<Entry>::iterator> entries_;
  Loader loader_;
  std::size_t capacity_ = 8;
  std::size_t max_bytes_ = 0;
  std::size_t bytes_ = 0;
  Stats stats_;
};

} // namespace srhd::game::arcade
