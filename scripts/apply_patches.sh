#!/usr/bin/env bash
# Apply patches/krkrsdl2/*.patch onto third_party/krkrsdl2. Idempotent.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
dest="$root/third_party/krkrsdl2"
patch_dir="$root/patches/krkrsdl2"
target="$dest/external/krkrz/external/freetype/src/gzip/zconf.h"

if [[ ! -f "$dest/CMakeLists.txt" ]]; then
  echo "missing third_party/krkrsdl2; run git submodule update --init --recursive" >&2
  exit 1
fi

shopt -s nullglob
patches=("$patch_dir"/*.patch)
if [[ ${#patches[@]} -eq 0 ]]; then
  echo "no patches in $patch_dir"
  exit 0
fi

for patch_file in "${patches[@]}"; do
  name="$(basename "$patch_file")"
  if git -C "$dest" apply --reverse --check "$patch_file" >/dev/null 2>&1; then
    echo "already applied: $name"
    continue
  fi
  echo "applying: $name"
  git -C "$dest" apply --check "$patch_file"
  git -C "$dest" apply "$patch_file"
done

if [[ ! -f "$target" ]]; then
  echo "missing $target after patch" >&2
  exit 1
fi
grep -q '^#if !defined(__MACTYPES__)$' "$target" || {
  echo "zconf.h guard was not updated" >&2
  exit 1
}
echo "patches ok"
