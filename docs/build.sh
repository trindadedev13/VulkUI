#!/bin/sh
# build.sh ABI: called by vapk. Needs ANDROID_NDK_HOME.
set -e
cmake -S . -B ".build/$1" -DANDROID_ABI="$1" -DANDROID_PLATFORM=android-26 \
        -DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" \
        -DCMAKE_BUILD_TYPE=Release
cmake --build ".build/$1" --parallel
