#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace srhd {

class PackageReader;

} // namespace srhd

namespace srhd::resources {

class ResourceStore {
public:
  ResourceStore();
  ~ResourceStore();
  ResourceStore(ResourceStore&& other) noexcept;
  ResourceStore& operator=(ResourceStore&& other) noexcept;
  ResourceStore(const ResourceStore&) = delete;
  ResourceStore& operator=(const ResourceStore&) = delete;

  void set_loose_root(std::string root);
  const std::string& loose_root() const noexcept { return loose_root_; }

  void add_package(std::string path);
  bool try_add_package(std::string path);
  void mount_configured(const std::vector<std::string>& mod_language,
                        const std::vector<std::string>& language,
                        const std::vector<std::string>& mod,
                        const std::vector<std::string>& base);
  void clear() noexcept;

  bool exists(const std::string& path) const;
  std::vector<std::uint8_t> read(const std::string& path) const;
  bool try_read(const std::string& path,
                std::vector<std::uint8_t>& destination) const;

  std::size_t package_count() const noexcept { return packages_.size(); }
  const std::vector<std::string>& package_paths() const noexcept {
    return package_paths_;
  }
  const std::vector<std::string>& errors() const noexcept { return errors_; }

private:
  bool read_loose(const std::string& path,
                  std::vector<std::uint8_t>& destination) const;

  std::string loose_root_;
  std::vector<std::unique_ptr<srhd::PackageReader>> packages_;
  std::vector<std::string> package_paths_;
  std::vector<std::string> errors_;
};

} // namespace srhd::resources
