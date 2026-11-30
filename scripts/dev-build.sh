#!/usr/bin/env bash
# Builds red on the host against the KDE Qt 6.11 snap SDK
# (kde-qt6-core24-sdk) — the same Qt the shipped snap consumes at runtime
# from the kf6-core24 content snap and that Flathub's KDE runtime provides,
# and with the cmake snap, the same cmake the snap build uses (build-snaps in
# snapcraft.yaml). Dev/prod parity: what compiles here is what ships.
#
#   scripts/dev-build.sh            # RelWithDebInfo into ./build
#   RED_BUILD_TYPE=Debug scripts/dev-build.sh
#   RED_CMAKE_ARGS="-DRED_WERROR=ON" scripts/dev-build.sh
#   scripts/dev-build.sh --tests    # also run ctest afterwards
set -euo pipefail

DIR="$(cd "$(dirname "$0")/.." && pwd)"
SDK=/snap/kde-qt6-core24-sdk/current
BUILD="${RED_BUILD_DIR:-$DIR/build}"
CMAKE=/snap/cmake/current/bin/cmake

# shellcheck source=snap-runtime-env.sh
source "$DIR/scripts/snap-runtime-env.sh"

if [ ! -d "$SDK/usr/lib/x86_64-linux-gnu/cmake/Qt6" ]; then
    echo "Qt SDK snap missing. Install with:" >&2
    echo "  sudo snap install kde-qt6-core24-sdk" >&2
    exit 1
fi
if [ ! -x "$CMAKE" ]; then
    echo "cmake snap missing (the cmake the snap build uses). Install with:" >&2
    echo "  sudo snap install cmake --classic" >&2
    exit 1
fi
if [ ! -d "$RED_RT/usr/lib/x86_64-linux-gnu" ]; then
    echo "kf6-core24 runtime snap missing (needed to run/test). Install with:" >&2
    echo "  sudo snap install kf6-core24" >&2
    exit 1
fi

red_prepare_runtime_farm "$BUILD"

# The SDK's own build tools (moc, rcc, lrelease, ...) need the SDK's
# libraries, some of which sit in the libproxy subdirectory. A few libraries
# those need are not on every host (libnettle.so.8, libsasl2.so.2, ...); link
# just the missing ones from core24 or the runtime snap. Not the whole core24
# farm: its older libs break host tools like /bin/sh. The cmake snap needs
# only libc, so none of this disturbs it (it does break a host cmake, which
# loads the SDK's curl and OpenSSL).
sdk_path="$SDK/usr/lib/x86_64-linux-gnu:$SDK/usr/lib/x86_64-linux-gnu/libproxy"
build_libs="$BUILD/build-libs"
mkdir -p "$build_libs"
missing="$(for tool in "$SDK"/usr/bin/qt6/* "$SDK"/usr/lib/qt6/libexec/*; do
    [ -x "$tool" ] && LD_LIBRARY_PATH="$sdk_path" ldd "$tool" 2>/dev/null
done | awk '/=> not found/ {print $1}' | sort -u)"
for lib in $missing; do
    for from in "$RED_CORE24_BASE" "$RED_RT/usr/lib/x86_64-linux-gnu"; do
        if [ -e "$from/$lib" ]; then
            ln -sf "$from/$lib" "$build_libs/$lib"
            break
        fi
    done
done
export LD_LIBRARY_PATH="$sdk_path:$build_libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# Extra CMake arguments: RED_CMAKE_ARGS="-DRED_WERROR=ON -DFOO=bar"
read -r -a EXTRA_ARGS <<< "${RED_CMAKE_ARGS:-}"

# The SDK keeps its CMake packages under lib/x86_64-linux-gnu/cmake, which
# CMake searches only when CMAKE_LIBRARY_ARCHITECTURE is set. Debian/Ubuntu
# compilers set it (the snap build sees it); others (Arch, Fedora) leave it
# empty. Without it, Qt's Qt6*Tools lookups (no NO_DEFAULT_PATH) fall through
# to the host's /usr/lib/cmake and run the host moc/rcc against the SDK's Qt,
# which fails as soon as the host Qt is newer (version `Qt_6.12' not found).
"$CMAKE" -S "$DIR" -B "$BUILD" \
    -DCMAKE_LIBRARY_ARCHITECTURE=x86_64-linux-gnu \
    -DCMAKE_BUILD_TYPE="${RED_BUILD_TYPE:-RelWithDebInfo}" \
    -DCMAKE_PREFIX_PATH="$SDK/usr" \
    -DQt6_DIR="$SDK/usr/lib/x86_64-linux-gnu/cmake/Qt6" \
    -DCMAKE_EXE_LINKER_FLAGS="-Wl,-rpath-link,$SDK/usr/lib/x86_64-linux-gnu -Wl,--allow-shlib-undefined" \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
    -DRED_SNAP_RUNTIME="$RED_RT" \
    -DRED_SNAP_RUNTIME_LIB_PATH="$(red_runtime_lib_path "$BUILD")" \
    "${EXTRA_ARGS[@]}"
"$CMAKE" --build "$BUILD" -j"$(nproc)"

# clangd / IDEs look for compile_commands.json at the repo root.
ln -sf "$BUILD/compile_commands.json" "$DIR/compile_commands.json"

if [ "${1:-}" = "--tests" ]; then
    "$DIR/scripts/dev-run.sh" --ctest
fi
