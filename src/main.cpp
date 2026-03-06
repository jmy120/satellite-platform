#include "app/cli.h"
#include <iostream>

int main(int argc, char** argv){
  try{
    auto cmd = scsp::app::parse_cmd(argc, argv);
    if(cmd.name == "help" || cmd.name == "--help" || cmd.name == "-h"){
      scsp::app::print_help();
      return 0;
    }
    if(cmd.name == "gen-walker") return scsp::app::cmd_gen_walker(cmd.args);
    if(cmd.name == "import-tle") return scsp::app::cmd_import_tle(cmd.args);
    if(cmd.name == "run") return scsp::app::cmd_run(cmd.args);

    std::cerr << "Unknown command: " << cmd.name << "\n";
    scsp::app::print_help();
    return 2;
  } catch(const std::exception& e){
    std::cerr << "Error: " << e.what() << "\n";
    return 1;
  }
}
