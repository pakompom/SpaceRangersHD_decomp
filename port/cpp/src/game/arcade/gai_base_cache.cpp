#include "srhd/game/arcade/gai_base_cache.hpp"

namespace srhd::game::arcade {

GaiBaseCache::GaiBaseCache(std::size_t capacity, std::size_t max_bytes)
    : capacity_(capacity), max_bytes_(max_bytes) {}

bool GaiBaseCache::get(const std::string& key, GaiComposeBase& out) {
  const auto found = entries_.find(key);
  if (found != entries_.end()) {
    items_.splice(items_.begin(), items_, found->second);
    out = found->second->base;
    ++stats_.hits;
    return true;
  }
  ++stats_.misses;
  if (!loader_) {
    return false;
  }
  GaiComposeBase base;
  if (!loader_(key, base)) {
    return false;
  }
  Entry entry;
  entry.key = key;
  entry.base = base;
  entry.bytes = base.image.pixels.size();
  bytes_ += entry.bytes;
  items_.push_front(std::move(entry));
  entries_[key] = items_.begin();
  while (items_.size() > capacity_ ||
         (max_bytes_ > 0 && bytes_ > max_bytes_)) {
    auto last = std::prev(items_.end());
    bytes_ -= last->bytes;
    entries_.erase(last->key);
    items_.erase(last);
    ++stats_.evictions;
  }
  out = base;
  return true;
}

void GaiBaseCache::clear() {
  items_.clear();
  entries_.clear();
  bytes_ = 0;
}

} // namespace srhd::game::arcade
