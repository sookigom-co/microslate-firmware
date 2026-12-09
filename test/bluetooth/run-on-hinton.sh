#!/bin/sh
# Build and run the shared Bluetooth list host tests on hinton-server (no device, no PlatformIO).
# Usage (from the repo root):  sh test/bluetooth/run-on-hinton.sh
set -e
tar czf - src/bluetooth_device_list.h src/bluetooth_device_list.cpp src/small_json.h src/small_json.cpp test/bluetooth | ssh hinton-server 'rm -rf /tmp/msbt && mkdir -p /tmp/msbt && cd /tmp/msbt && tar xzmf - &&
  g++ -std=c++17 -Wall -Wextra -g -fsanitize=address,undefined -I src test/bluetooth/test_bluetooth_device_list.cpp src/bluetooth_device_list.cpp src/small_json.cpp -o /tmp/msbt/t &&
  /tmp/msbt/t'
