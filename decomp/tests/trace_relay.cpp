/**
 * @file
 * The relay of a room for the internet, `port/pc/relay.cpp`, without the game. `test_relay.py` attacks it. Built with the compiler's
 * check of memory, so every byte that is read or written outside of its place ends the program.
 */
#include "../../port/pc/relay.hpp"
#include <iostream>
#include <string>
/** `room key port`: opens it, prints the port, and closes it at the end of the input. */
int main(int n,char** v){
    if(n<4)return 2;
    pc::Relay relay;
    if(!relay.openInternet(v[1],v[2],true,atoi(v[3])))return 3;
    std::cout<<relay.port()<<std::endl;
    std::string line;
    while(std::getline(std::cin,line))for(const auto& s:relay.notes())std::cout<<s<<std::endl;
    return 0;
}
