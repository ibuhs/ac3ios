#!/bin/bash
# Run after a successful Ninja build to capture the port's non-game dependencies.
set -euo pipefail
inputs=$(cd "${1:?Pass the prepared local directory}" && pwd -P)
cd "$(dirname "$0")/.."
out=$PWD
headers=$(mktemp)
trap 'rm -f "$headers"' EXIT
ninja -C build -t deps | awk -v root="    $inputs/" '
  index($0,root)==1 {
    path=substr($0,length(root)+1)
    if(path ~ /^rexglue-source\/include\//) print path
  }' | LC_ALL=C sort -u > "$headers"
grep -qx 'rexglue-source/include/rex/ppc/context.h' "$headers" || {
  echo "Build with PORT_INPUTS=$inputs first" >&2; exit 1;
}
cd "$inputs"
export COPYFILE_DISABLE=1
stage=$(mktemp -d)
trap 'rm -rf "$stage"; rm -f "$headers"' EXIT
tar -chf - --exclude='._*' --exclude='.DS_Store' -T "$headers" \
  rexglue-sdk/licenses rexglue-source/thirdparty/sdl3/include/SDL3/SDL_main.h \
  rexglue-source/out/ios-arm64/*.dylib xenios-gpu/ios/librexgpu-xenos-metal.dylib | tar -xf - -C "$stage"
mv "$stage/rexglue-sdk/licenses" "$stage/licenses"
"$out/ci/clean-runtime.sh" "$stage"
tar -czf "$out/toolchain.tar.gz" -C "$stage" licenses rexglue-source xenios-gpu
