#!/bin/sh
set -eu
c++ -std=c++20 -Iout/deps/JUCE-8.0.6/modules/juce_audio_processors/format_types/VST3_SDK tests/native.cpp -ldl -o out/native
out/native out/Keyless_artefacts/Release/VST3/KEYLESS.vst3/Contents/x86_64-linux/KEYLESS.so
