#!/bin/bash
# Build, test and package Desktop Pet on a Mac.
#   desktop/build-mac.sh            build for this Mac and run the tests
#   desktop/build-mac.sh package    the same, then make a zip others can run (dist/)
# Needs: Xcode command line tools, and `brew install cmake ninja qt`.
# QT_DIR=/path/to/Qt/6.x/macos picks another Qt; ARCHS="arm64;x86_64" builds universal
# (Homebrew's Qt covers only the Mac it is installed on).
set -euo pipefail
cd "$(dirname "$0")/.."
[ "$(uname)" = Darwin ] || { echo "This script is for macOS." >&2; exit 1; }

QT_DIR="${QT_DIR:-$(brew --prefix qt 2>/dev/null || true)}"
[ -d "$QT_DIR" ] || { echo "Qt not found. Run: brew install cmake ninja qt" >&2; exit 1; }
BUILD="${BUILD_DIR:-build-mac}"
APP="$BUILD/bin/DesktopPet.app"

cmake -S desktop -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$QT_DIR" -DCMAKE_OSX_ARCHITECTURES="${ARCHS:-$(uname -m)}"
cmake --build "$BUILD" --parallel
QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD" --output-on-failure --no-tests=error
echo "Built $APP"
[ "${1:-}" = package ] || exit 0

STAGE="$BUILD/stage"
rm -rf "$STAGE"
mkdir -p "$STAGE" dist
ditto "$APP" "$STAGE/Desktop Pet.app"
"$QT_DIR/bin/macdeployqt" "$STAGE/Desktop Pet.app" -qmldir=. \
  -executable="$STAGE/Desktop Pet.app/Contents/MacOS/pet-helper"
# Ad-hoc signature: required to run on Apple silicon. It is not a Developer ID, so
# Gatekeeper still warns people who download it.
codesign --force --deep --sign - "$STAGE/Desktop Pet.app"
codesign --verify --deep --strict "$STAGE/Desktop Pet.app"
ditto -c -k --keepParent "$STAGE/Desktop Pet.app" dist/DesktopPet-macos.zip
(cd dist && shasum -a 256 DesktopPet-macos.zip | tee SHA256SUMS-macos.txt)
