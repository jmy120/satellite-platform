#pragma once
#include <string>
#include <vector>

namespace scsp::app {

struct Cmd {
  std::string name;
  std::vector<std::string> args;
};

Cmd parse_cmd(int argc, char** argv);

int cmd_run(const std::vector<std::string>& args);
int cmd_gen_walker(const std::vector<std::string>& args);
int cmd_import_tle(const std::vector<std::string>& args);

void print_help();

} // namespace scsp::app
