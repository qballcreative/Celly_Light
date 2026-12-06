#!/bin/sh
# Runs the Celly Light controller logic tests on your computer (no hardware).
# Needs a C++ compiler (macOS: xcode-select --install).
cd "$(dirname "$0")"
S=../../src
c++ -std=gnu++17 -w -Istubs -I$S test.cpp mocks.cpp $S/Celly.cpp $S/Settings.cpp $S/Leds.cpp -o celly_test && ./celly_test
