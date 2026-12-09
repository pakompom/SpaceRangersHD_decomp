#include "srhd/assets/gi_decoder.hpp"
#include "srhd/package_reader.hpp"

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  try {
    const char* root = std::getenv("SRHD_GOG_ROOT");
    const std::string package =
        argc > 1 ? argv[1]
                 : std::string(root ? root : "") + "/DATA/mainmenu.pkg";
    const std::string entry =
        argc > 2 ? argv[2] : "DATA/FormMain3/MicroText.gi";

    const srhd::PackageReader reader(package);
    const auto bytes = reader.read_file(entry);
    const auto image = srhd::assets::decode_gi(bytes);

    std::uint64_t checksum = 1469598103934665603ULL;
    for (const auto byte : image.pixels) {
      checksum ^= byte;
      checksum *= 1099511628211ULL;
    }
    std::cout << "package: " << package << "\nentry: " << entry
              << "\nsize: " << bytes.size() << "\ndimensions: " << image.width
              << "x" << image.height << "\nstride: " << image.stride_bytes
              << "\nbytes: " << image.pixels.size()
              << "\nchecksum: " << checksum << "\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "srhd_slice_host: " << error.what() << "\n";
    return 1;
  }
}
