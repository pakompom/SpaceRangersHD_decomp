#include "srhd/resources/resource_store.hpp"

#include "srhd/package_reader.hpp"
#include "srhd/resources/byte_buffer.hpp"

#include <filesystem>
#include <stdexcept>
#include <utility>

namespace srhd::resources {

ResourceStore::ResourceStore() = default;
ResourceStore::~ResourceStore() = default;
ResourceStore::ResourceStore(ResourceStore&&) noexcept = default;
ResourceStore& ResourceStore::operator=(ResourceStore&&) noexcept = default;

void ResourceStore::set_loose_root(std::string root) {
  loose_root_ = std::move(root);
}

void ResourceStore::add_package(std::string path) {
  auto reader = std::make_unique<srhd::PackageReader>(path);
  package_paths_.push_back(std::move(path));
  packages_.push_back(std::move(reader));
}

bool ResourceStore::try_add_package(std::string path) {
  try {
    add_package(std::move(path));
    return true;
  } catch (const std::runtime_error& error) {
    errors_.emplace_back(error.what());
    return false;
  }
}

void ResourceStore::mount_configured(
    const std::vector<std::string>& mod_language,
    const std::vector<std::string>& language,
    const std::vector<std::string>& mod,
    const std::vector<std::string>& base) {
  clear();
  for (const auto* group : {&mod_language, &language, &mod, &base}) {
    for (const auto& path : *group) {
      try_add_package(path);
    }
  }
}

void ResourceStore::clear() noexcept {
  packages_.clear();
  package_paths_.clear();
  errors_.clear();
}

bool ResourceStore::read_loose(const std::string& path,
                               std::vector<std::uint8_t>& destination) const {
  if (loose_root_.empty()) {
    return false;
  }
  std::filesystem::path candidate(path);
  if (!candidate.is_absolute()) {
    candidate = std::filesystem::path(loose_root_) / candidate;
  }
  std::error_code status;
  if (!std::filesystem::is_regular_file(candidate, status)) {
    return false;
  }
  destination = ByteBuffer::from_file(candidate.string()).bytes();
  return true;
}

bool ResourceStore::exists(const std::string& path) const {
  std::vector<std::uint8_t> ignored;
  if (read_loose(path, ignored)) {
    return true;
  }
  for (const auto& package : packages_) {
    if (package->find_entry(path) != nullptr) {
      return true;
    }
  }
  return false;
}

bool ResourceStore::try_read(const std::string& path,
                             std::vector<std::uint8_t>& destination) const {
  if (read_loose(path, destination)) {
    return true;
  }
  for (const auto& package : packages_) {
    if (package->find_entry(path) == nullptr) {
      continue;
    }
    try {
      destination = package->read_file(path);
      return true;
    } catch (const std::runtime_error&) {
      return false;
    }
  }
  return false;
}

std::vector<std::uint8_t>
ResourceStore::read(const std::string& path) const {
  std::vector<std::uint8_t> result;
  if (try_read(path, result)) {
    return result;
  }
  throw std::runtime_error("Resource not found: " + path);
}

} // namespace srhd::resources
