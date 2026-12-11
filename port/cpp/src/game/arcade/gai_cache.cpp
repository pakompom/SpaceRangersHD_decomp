#include "srhd/game/arcade/gai_cache.hpp"

#include <utility>

namespace srhd::game::arcade {

namespace {
std::string make_key(const std::string& key, int index) {
  return key + '#' + std::to_string(index);
}

std::size_t frame_bytes(const GaiFrameImage& frame) {
  return 64 + static_cast<std::size_t>(frame.image.width) *
                  frame.image.height * 4u;
}
} // namespace

GaiFrameCache::GaiFrameCache(std::size_t capacity, std::size_t max_bytes)
    : capacity_(capacity), max_bytes_(max_bytes) {}

bool GaiFrameCache::get(const std::string& key, int index, GaiFrameImage& out) {
  const std::string id = make_key(key, index);
  auto found = entries_.find(id);
  if (found != entries_.end()) {
    ++stats_.hits;
    items_.splice(items_.begin(), items_, found->second);
    out = found->second->frame;
    return found->second->frame.present;
  }

  ++stats_.misses;
  if (!loader_) {
    return false;
  }
  GaiFrameImage frame;
  if (!loader_(key, index, frame)) {
    return false;
  }
  out = frame;

  const std::size_t bytes = frame_bytes(frame);
  if (capacity_ == 0 || bytes > max_bytes_) {
    return frame.present;
  }
  items_.push_front(Entry{id, index, frame, bytes});
  entries_[id] = items_.begin();
  bytes_ += bytes;
  while (items_.size() > capacity_ || bytes_ > max_bytes_) {
    Entry& victim = items_.back();
    bytes_ -= victim.bytes;
    entries_.erase(victim.key);
    items_.pop_back();
    ++stats_.evictions;
  }
  return frame.present;
}

void GaiFrameCache::clear() {
  items_.clear();
  entries_.clear();
  bytes_ = 0;
}

} // namespace srhd::game::arcade
