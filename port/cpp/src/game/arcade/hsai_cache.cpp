#include "srhd/game/arcade/hsai_cache.hpp"

namespace srhd::game::arcade {

namespace {
std::string cache_key(const std::string& key, int index) {
  return key + '#' + std::to_string(index);
}
std::size_t image_bytes(const slice::Image& image) {
  return image.pixels.size();
}
} // namespace

HsaiFrameCache::HsaiFrameCache(std::size_t capacity, std::size_t max_bytes)
    : capacity_(capacity), max_bytes_(max_bytes) {}

bool HsaiFrameCache::get(const std::string& key, int index,
                         slice::Image& out) {
  const std::string full = cache_key(key, index);
  const auto found = entries_.find(full);
  if (found != entries_.end()) {
    items_.splice(items_.begin(), items_, found->second);
    out = found->second->image;
    ++stats_.hits;
    return true;
  }
  ++stats_.misses;
  if (!loader_) {
    return false;
  }
  slice::Image image;
  if (!loader_(key, index, image)) {
    return false;
  }
  Entry entry;
  entry.key = key;
  entry.index = index;
  entry.image = image;
  entry.bytes = image_bytes(image);
  bytes_ += entry.bytes;
  items_.push_front(std::move(entry));
  entries_[full] = items_.begin();
  while (items_.size() > capacity_ ||
         (max_bytes_ > 0 && bytes_ > max_bytes_)) {
    auto last = std::prev(items_.end());
    bytes_ -= last->bytes;
    entries_.erase(cache_key(last->key, last->index));
    items_.erase(last);
    ++stats_.evictions;
  }
  out = image;
  return true;
}

void HsaiFrameCache::clear() {
  items_.clear();
  entries_.clear();
  bytes_ = 0;
}

} // namespace srhd::game::arcade
