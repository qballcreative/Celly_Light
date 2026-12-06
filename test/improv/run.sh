#!/bin/sh
# Improv Wi-Fi protocol tests, on your computer (no hardware).
cd "$(dirname "$0")" && c++ -std=gnu++17 -Wall test_improv.cpp -o improv_test && ./improv_test
