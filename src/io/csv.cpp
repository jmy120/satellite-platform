#include "csv.h"
#include <fstream>
#include <stdexcept>

namespace scsp::io {

void write_lines(const std::string& path, const std::vector<std::string>& lines){
  std::ofstream f(path, std::ios::binary);
  if(!f) throw std::runtime_error("Cannot open file: " + path);
  for(const auto& l : lines){
    f << l << "\n";
  }
}

} // namespace scsp::io
