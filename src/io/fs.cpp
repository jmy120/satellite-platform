#include "fs.h"
#include <filesystem>

namespace scsp::io {

void ensure_dir(const std::string& path){
  std::filesystem::create_directories(std::filesystem::path(path));
}

std::string join(const std::string& a, const std::string& b){
  return (std::filesystem::path(a) / std::filesystem::path(b)).string();
}

} // namespace scsp::io
