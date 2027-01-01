#!/bin/bash
# Build, install and launch the app on a booted simulator.
# usage: ios/tools/run-simulator.sh [SIMULATOR_UDID] [console-seconds]
set -e
D=${1:-booted}
cd "$(dirname "$0")/.."
mkdir -p build
xcodebuild -project ZeldaHD2D.xcodeproj -scheme ZeldaHD2D -sdk iphonesimulator -arch arm64 -configuration Debug \
  -derivedDataPath build/dd CODE_SIGNING_ALLOWED=NO build > build/xcb.log 2>&1 || { grep -E "error:" build/xcb.log | sort -u | head -20; exit 1; }
xcrun simctl terminate $D com.example.zelda3hd2d 2>/dev/null || true
xcrun simctl install $D build/dd/Build/Products/Debug-iphonesimulator/ZeldaHD2D.app
timeout ${2:-60} xcrun simctl launch --console-pty $D com.example.zelda3hd2d
