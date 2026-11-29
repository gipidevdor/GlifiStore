#include "vfs/native_file.hpp"

[[nodiscard]] glifistore::Result<std::uint64_t>
platform_size_witness(const glifistore::vfs::detail::NativeFile &file) {
  return file.size();
}
