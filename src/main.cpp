#include "vm.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc,char** argv) {
    try {
        if(argc<2 || std::string(argv[1])=="help") {
            std::cout<<"Cobalt 0.2.0\nUsage: cobalt <tokens|check|run> file.co\n"; return 0;
        }
        if(argc<3) throw cobalt::Error("expected a source file");
        std::ifstream input(argv[2]); if(!input) throw cobalt::Error("cannot open source file");
        std::string source((std::istreambuf_iterator<char>(input)),{});
        auto tokens=cobalt::Lexer(source).run();
        const std::string command=argv[1];
        if(command=="tokens") {
            for(const auto& token:tokens) std::cout<<token.line<<" "<<static_cast<int>(token.kind)<<" "<<token.text<<"\n";
            return 0;
        }
        auto program=cobalt::Parser(std::move(tokens)).run();
        cobalt::Checker(program).run();
        if(command=="check") { std::cout<<"OK: no type errors\n"; return 0; }
        if(command=="run") { cobalt::VM(program).run(); return 0; }
        throw cobalt::Error("unknown command: "+command);
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n'; return 1;
    }
}
