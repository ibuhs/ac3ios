#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 ci/entry.py inputs/input
cp port/*_manifest.toml inputs/
for file in port/overrides*.toml; do
  if [[ -f "$file" ]]; then cp "$file" inputs/; fi
done
cp -R port/templates inputs/
cd inputs
./rexglue-sdk/bin/rexglue codegen *_manifest.toml
test -s generated/default/sources.cmake
