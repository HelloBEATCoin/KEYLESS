#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $(uname -s) == Darwin ]] || { echo "macOS required"; exit 1; }
cmake -S . -B out-mac -DCMAKE_BUILD_TYPE=Release
cmake --build out-mac --config Release --parallel 2 --target Keyless_VST3 Keyless_AU Keyless_Standalone
root="$PWD/out-mac/Keyless_artefacts/Release"
app="$root/Standalone/KEYLESS.app"
au="$root/AU/KEYLESS.component"
vst="$root/VST3/KEYLESS.vst3"
for bundle in "$au" "$vst" "$app"; do
  test -d "$bundle"
  plutil -lint "$bundle/Contents/Info.plist"
  codesign --force --sign - "$bundle"
  codesign --verify --strict "$bundle"
done
mkdir -p out-mac/check
(cd out-mac/check && "$app/Contents/MacOS/KEYLESS" --self-test)
if [[ ${1:-} == --auval ]]; then
  target="$HOME/Library/Audio/Plug-Ins/Components/KEYLESS.component"
  if [[ -e "$target" || -L "$target" ]]; then
    echo "Existing component preserved. Cannot validate a second copy with this identifier."
    exit 2
  fi
  mkdir -p "$(dirname "$target")"
  ln -s "$au" "$target"
  trap 'if [[ $(readlink "$target" || true) == "$au" ]]; then unlink "$target"; fi' EXIT
  auval -v aufx Klss Kyls | tee out-mac/check/auval.txt
fi
