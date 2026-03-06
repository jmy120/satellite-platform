#include "tle.h"
#include <fstream>
#include <stdexcept>
#include <string>

namespace scsp::io {

static std::string rstrip(std::string s){
  while(!s.empty() && (s.back()=='\r' || s.back()=='\n' || s.back()==' ' || s.back()=='\t')) s.pop_back();
  return s;
}

std::vector<Tle> read_tle_file(const std::string& path){
  std::ifstream f(path);
  if(!f) throw std::runtime_error("Cannot open TLE file: " + path);

  std::vector<std::string> lines;
  std::string line;
  while(std::getline(f, line)){
    line = rstrip(line);
    if(line.empty()) continue;
    lines.push_back(line);
  }

  std::vector<Tle> out;
  for(size_t i=0; i<lines.size(); ){
    Tle t;
    if(lines[i].size()>0 && (lines[i][0] != '1' && lines[i][0] != '2')){
      t.name = lines[i];
      if(i+2 >= lines.size()) break;
      t.line1 = lines[i+1];
      t.line2 = lines[i+2];
      i += 3;
    } else {
      // no name
      t.name = "SAT-" + std::to_string(out.size());
      if(i+1 >= lines.size()) break;
      t.line1 = lines[i];
      t.line2 = lines[i+1];
      i += 2;
    }
    out.push_back(t);
  }
  return out;
}

} // namespace scsp::io
