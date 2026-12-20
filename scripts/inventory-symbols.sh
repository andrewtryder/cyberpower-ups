#!/usr/bin/env bash
# List exported dynamic symbols from the built library (inventory for ABI CI).
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
lib=""
for candidate in "$root/build/libcyberpower-ups."* "$root/build-shared/libcyberpower-ups."*; do
  if [[ -f "$candidate" ]]; then
    lib="$candidate"
    break
  fi
done
if [[ -z "$lib" ]]; then
  echo "inventory-symbols: no libcyberpower-ups in build/ or build-shared/" >&2
  exit 1
fi
echo "# $lib"
if command -v nm >/dev/null 2>&1; then
  nm -gU "$lib" 2>/dev/null | c++filt || nm -g "$lib" | c++filt
elif command -v llvm-nm >/dev/null 2>&1; then
  llvm-nm -g "$lib" | c++filt
else
  echo "inventory-symbols: nm not found" >&2
  exit 1
fi