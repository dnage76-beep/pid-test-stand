#!/bin/sh
# Build and run the PC simulation of both radio sketches (needs a host g++).
cd "$(dirname "$0")"
g++ -std=c++17 -Wall -Wno-unused -include algorithm -Imock sim.cpp -o sim && ./sim
