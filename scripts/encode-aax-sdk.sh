#!/bin/bash
# Encode a minimal AAX SDK tarball as base64 chunks for GitHub Actions secrets.
#
# The AAX SDK is proprietary (Avid) and cannot be committed to a public repo.
# This script creates a minimal tarball containing only the files needed for
# the CMake build, base64-encodes it, and splits into chunks that fit within
# GitHub's 48KB secret size limit.
#
# Usage:
#   ./scripts/encode-aax-sdk.sh [SDK_DIR]
#   ./scripts/encode-aax-sdk.sh --copy          # interactive clipboard helper
#
# After running, set the secrets:
#   gh secret set AAX_SDK_B64_1 < aax_sdk_part_1.b64
#   gh secret set AAX_SDK_B64_2 < aax_sdk_part_2.b64
#   ...

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

# Parse arguments
COPY_MODE=false
SDK_DIR=""
for arg in "$@"; do
  case "$arg" in
    --copy) COPY_MODE=true ;;
    *) SDK_DIR="$arg" ;;
  esac
done

# Default SDK location
if [ -z "$SDK_DIR" ]; then
  SDK_DIR="$REPO_ROOT/AAX/aax-sdk-2-9-0"
fi

if [ ! -d "$SDK_DIR" ]; then
  echo "Error: AAX SDK not found at $SDK_DIR"
  echo "Usage: $0 [SDK_DIR]"
  exit 1
fi

if [ ! -f "$SDK_DIR/Interfaces/AAX.h" ]; then
  echo "Error: $SDK_DIR does not look like an AAX SDK (missing Interfaces/AAX.h)"
  exit 1
fi

SDK_NAME="$(basename "$SDK_DIR")"
SDK_PARENT="$(dirname "$SDK_DIR")"
OUTPUT_DIR="$REPO_ROOT"

# Detect base64 command options (macOS vs GNU)
if base64 --help 2>&1 | grep -q '\-w'; then
  B64_OPTS="-w 0"  # GNU base64: no line wrapping
else
  B64_OPTS=""      # macOS base64: no wrapping by default
fi

echo "Encoding minimal AAX SDK for CI..."
echo "  Source: $SDK_DIR"

original_size=$(du -sh "$SDK_DIR" | cut -f1)
echo "  Full SDK size: $original_size"

# Create minimal tarball with only files needed for CMake build:
#   - CMakeLists.txt, CMakePresets.json   (root cmake)
#   - cmake/                              (SDK cmake helpers + Info.plist template)
#   - Interfaces/                         (headers including AAX.h)
#   - Libs/AAXLibrary/                    (static lib: CMakeLists + source + include)
#   - Extensions/Topology/               (AAX_CMonolithicParameters)
#   - Extensions/GUI/CMakeLists.txt       (required by root CMakeLists add_subdirectory)
#   - Utilities/PlugIn.ico                (Windows bundle icon)
echo "  Creating minimal tarball (xz compression)..."

(cd "$SDK_PARENT" && tar -cJf - \
  "$SDK_NAME/CMakeLists.txt" \
  "$SDK_NAME/CMakePresets.json" \
  "$SDK_NAME/cmake" \
  "$SDK_NAME/Interfaces" \
  "$SDK_NAME/Libs/AAXLibrary/CMakeLists.txt" \
  "$SDK_NAME/Libs/AAXLibrary/source" \
  "$SDK_NAME/Libs/AAXLibrary/include" \
  "$SDK_NAME/Extensions/Topology" \
  "$SDK_NAME/Extensions/GUI/CMakeLists.txt" \
  "$SDK_NAME/Utilities/PlugIn.ico" \
  2>/dev/null) | base64 $B64_OPTS > "$OUTPUT_DIR/aax_sdk.b64"

encoded_size=$(wc -c < "$OUTPUT_DIR/aax_sdk.b64")
echo "  Encoded size: $encoded_size bytes ($(echo "$encoded_size / 1024" | bc)KB)"

# Split into chunks that fit in GitHub secrets (48KB limit, 45KB with margin)
CHUNK_SIZE=45000
if [ "$encoded_size" -gt "$CHUNK_SIZE" ]; then
  echo "  Splitting into chunks (GitHub 48KB secret limit)..."

  # Use split with platform-appropriate options
  if split --version 2>/dev/null | grep -q 'GNU'; then
    split -b $CHUNK_SIZE -d -a 2 "$OUTPUT_DIR/aax_sdk.b64" "$OUTPUT_DIR/aax_sdk_part_"
  else
    split -b $CHUNK_SIZE "$OUTPUT_DIR/aax_sdk.b64" "$OUTPUT_DIR/aax_sdk_part_"
  fi

  # Rename to numbered files (split uses aa, ab, ac...)
  i=1
  for part in "$OUTPUT_DIR"/aax_sdk_part_*; do
    mv "$part" "$OUTPUT_DIR/aax_sdk_part_$i.b64"
    part_size=$(wc -c < "$OUTPUT_DIR/aax_sdk_part_$i.b64")
    echo "    Part $i: $part_size bytes"
    i=$((i + 1))
  done
  NUM_PARTS=$((i - 1))
  echo "  Split into $NUM_PARTS parts"
else
  # Single chunk fits in one secret
  mv "$OUTPUT_DIR/aax_sdk.b64" "$OUTPUT_DIR/aax_sdk_part_1.b64"
  NUM_PARTS=1
  echo "  Fits in a single secret (no splitting needed)"
fi

# Verify round-trip
echo ""
echo "Verifying decode round-trip..."
VERIFY_DIR=$(mktemp -d)
cat "$OUTPUT_DIR"/aax_sdk_part_*.b64 | base64 -d | tar xJf - -C "$VERIFY_DIR"
if [ -f "$VERIFY_DIR/$SDK_NAME/Interfaces/AAX.h" ]; then
  echo "  Round-trip OK: AAX.h found in decoded output"
else
  echo "  ERROR: Round-trip verification failed!"
  rm -rf "$VERIFY_DIR"
  exit 1
fi
rm -rf "$VERIFY_DIR"

# Print instructions
echo ""
echo "=== Set GitHub secrets ==="
echo ""
for i in $(seq 1 $NUM_PARTS); do
  echo "gh secret set AAX_SDK_B64_$i < aax_sdk_part_$i.b64"
done
echo ""
echo "The CI workflow is configured for up to 20 parts."
echo "Unused slots are harmless (empty secrets contribute nothing)."

# Interactive clipboard helper (macOS only)
if [ "$COPY_MODE" = true ] && command -v pbcopy &> /dev/null; then
  echo ""
  echo "=== Copying secrets to clipboard ==="
  echo ""

  for i in $(seq 1 $NUM_PARTS); do
    read -p "Copy AAX_SDK_B64_$i to clipboard? [Y/n] " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Nn]$ ]]; then
      cat "$OUTPUT_DIR/aax_sdk_part_$i.b64" | pbcopy
      echo "Copied! Paste into GitHub as: AAX_SDK_B64_$i"
      if [ $i -lt $NUM_PARTS ]; then
        read -p "Press Enter when ready for next secret..."
      fi
    fi
  done
  echo ""
  echo "All done!"
elif [ "$COPY_MODE" = false ]; then
  echo ""
  echo "Tip: Run with --copy to interactively copy each secret to clipboard (macOS):"
  echo "  $0 --copy"
fi
