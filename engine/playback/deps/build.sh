#!/usr/bin/env bash
# Fetches, checks and builds the outside parts for one target.
#   deps/build.sh linux | windows | android-arm64 | android-arm | android-x86_64
# Result: .deps/<target>/{include,lib,bin}. FFmpeg stays a separate shared library (LGPL).
# Android needs ANDROID_NDK_HOME. Windows is cross-built with MinGW-w64 (posix threads).
set -euo pipefail
T="${1:?which target?}"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="${HEM_DEPS_DIR:-$HERE/../.deps}"; mkdir -p "$ROOT/dl" "$ROOT/src"; ROOT="$(cd "$ROOT" && pwd)"
source "$HERE/versions.sh"
JOBS="${JOBS:-$(nproc)}"
OUT="$ROOT/$T"; B="$ROOT/build-$T"
STAMP="$OUT/.done-$(cat "$HERE/versions.sh" "$HERE/build.sh" "$HERE/openmpt/CMakeLists.txt" | sha256sum | cut -c1-16)"
[ -f "$STAMP" ] && { echo "$T: already built"; exit 0; }
rm -rf "$OUT" "$B"; mkdir -p "$OUT" "$B"

fetch() { # url sha file
  local f="$ROOT/dl/$3"
  if ! { [ -f "$f" ] && echo "$2  $f" | sha256sum -c --quiet - 2>/dev/null; }; then
    curl -fsSL --retry 4 -o "$f.$$" "$1"
    echo "$2  $f.$$" | sha256sum -c --quiet - || { echo "CHECKSUM MISMATCH: $1"; exit 1; }
    mv "$f.$$" "$f"
  fi
}
unpack() { # file dir : own copy per target so targets can build side by side
  mkdir -p "$B/$2"; tar xf "$ROOT/dl/$1" -C "$B/$2" --strip-components=1
}
fetch "$FFMPEG_URL" "$FFMPEG_SHA" ffmpeg.tar.gz;   unpack ffmpeg.tar.gz ffmpeg
fetch "$TAGLIB_URL" "$TAGLIB_SHA" taglib.tar.gz;   unpack taglib.tar.gz taglib
fetch "$SOXR_URL" "$SOXR_SHA" soxr.tar.xz;         unpack soxr.tar.xz soxr
fetch "$OPENMPT_URL" "$OPENMPT_SHA" openmpt.tar.gz; unpack openmpt.tar.gz openmpt

CM=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$OUT" -DCMAKE_INSTALL_LIBDIR=lib
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5)
FF=(--prefix="$OUT" --enable-shared --disable-static --enable-pic)
case "$T" in
  linux) ;;
  windows)
    P=x86_64-w64-mingw32
    cat > "$B/tc.cmake" <<X
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_C_COMPILER $P-gcc-posix)
set(CMAKE_CXX_COMPILER $P-g++-posix)
set(CMAKE_RC_COMPILER $P-windres)
set(CMAKE_FIND_ROOT_PATH /usr/$P)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
X
    CM+=(-DCMAKE_TOOLCHAIN_FILE="$B/tc.cmake")
    FF+=(--enable-cross-compile --cross-prefix=$P- --cc=$P-gcc-posix --arch=x86_64 --target-os=mingw32
         --extra-ldflags=-static-libgcc --enable-w32threads --disable-pthreads) ;;
  android-*)
    : "${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME}"
    API=26; TB="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin"
    case "$T" in
      android-arm64) ABI=arm64-v8a TRI=aarch64-linux-android ARCH=aarch64 ;;
      android-arm) ABI=armeabi-v7a TRI=armv7a-linux-androideabi ARCH=arm
        FF+=(--cpu=armv7-a --enable-neon) ;;
      android-x86_64) ABI=x86_64 TRI=x86_64-linux-android ARCH=x86_64 ;;
      *) echo "unknown target $T"; exit 1 ;;
    esac
    CM+=(-DCMAKE_TOOLCHAIN_FILE="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake" -DANDROID_ABI=$ABI
         -DANDROID_PLATFORM=android-$API -DANDROID_STL=c++_shared)
    # 16 KB pages: newer phones refuse libraries without this.
    FF+=(--enable-cross-compile --target-os=android --arch=$ARCH --cc="$TB/$TRI$API-clang" --cxx="$TB/$TRI$API-clang++"
         --ar="$TB/llvm-ar" --nm="$TB/llvm-nm" --ranlib="$TB/llvm-ranlib" --strip="$TB/llvm-strip"
         --extra-ldflags=-Wl,-z,max-page-size=16384) ;;
  *) echo "unknown target $T"; exit 1 ;;
esac

taglib() { cmake -S "$B/taglib" -B "$B/taglib-b" "${CM[@]}" -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DWITH_ZLIB=OFF \
  && cmake --build "$B/taglib-b" -j "$JOBS" && cmake --install "$B/taglib-b"; }
soxr() { local simd=(); [ "$T" = android-arm ] && simd=(-DWITH_CR32S=OFF -DWITH_CR64S=OFF)
  cmake -S "$B/soxr" -B "$B/soxr-b" "${CM[@]}" -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTS=OFF -DWITH_OPENMP=OFF \
  -DWITH_LSR_BINDINGS=OFF -DWITH_DEV_TRACE=OFF "${simd[@]}" \
  && cmake --build "$B/soxr-b" -j "$JOBS" && cmake --install "$B/soxr-b"; }
openmpt() { cmake -S "$HERE/openmpt" -B "$B/openmpt-b" "${CM[@]}" -DOMPT="$B/openmpt" \
  && cmake --build "$B/openmpt-b" -j "$JOBS" && cmake --install "$B/openmpt-b"; }
ffmpeg() {
  cd "$B/ffmpeg"
  # Audio only: every audio decoder the project has, no video, no network, no GPL or non-free parts.
  local dec
  dec=$(awk '/^\/\* audio codecs \*\//{on=1} /^\/\* subtitles \*\//{on=0}
             on && /ff_[a-z0-9_]+_decoder/{match($0,/ff_[a-z0-9_]+_decoder/); s=substr($0,RSTART+3,RLENGTH-11); printf "%s,",s}' libavcodec/allcodecs.c)
  ./configure "${FF[@]}" --disable-programs --disable-doc --disable-debug --disable-autodetect --disable-network \
    --disable-avdevice --disable-avfilter --disable-swscale --disable-encoders --disable-muxers --disable-hwaccels \
    --disable-decoders --enable-decoder="${dec%,}" --disable-protocols --enable-protocol=file \
    && make -j "$JOBS" && make install
}
for p in taglib soxr openmpt ffmpeg; do
  ( set -e; $p ) > "$B/$p.log" 2>&1 || { echo "$T: $p FAILED"; tail -40 "$B/$p.log"; exit 1; }
  echo "$T: $p ok"
done
grep -E "^License:" "$B/ffmpeg.log" || true
touch "$STAMP"
