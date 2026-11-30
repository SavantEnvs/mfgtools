#!/usr/bin/env bash
#
# mayhem/build.sh — build mfgtools' libuuu (sanitized, for the fuzz harnesses, and with
# normal flags, for the self-test) plus the harnesses and their standalone reproducers.
#
# libuuu is compiled from the same source list as libuuu/CMakeLists.txt (Linux: hid-libusb.cpp,
# not hid-apple.cpp) instead of through CMake: CMake's custom command regenerates gitversion.h
# with libuuu/gen_ver.sh, which hard-fails when `git describe` cannot run (shallow clone, no
# tags, a foreign uid's "dubious ownership"). Here gitversion.h is written into the build dir
# with the same macro, falling back to a fixed version string. Everything lands in
# mayhem/build/ (gitignored); re-running rebuilds it in place.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

SRC="${SRC:-/mayhem}"
cd "$SRC"
B="$SRC/mayhem/build"
mkdir -p "$B/gen" "$B/fuzz" "$B/test" "$B/bin"

ver="$(git -c safe.directory="$SRC" describe --long 2>/dev/null || true)"
[ -n "$ver" ] || ver="uuu_1.5.0-0-gunknown"
printf '#define GIT_VERSION "lib%s"\n' "$ver" > "$B/gen/gitversion.h.tmp"
# only touch the header when it changes, so a re-run does not need to recompile version.cpp
cmp -s "$B/gen/gitversion.h.tmp" "$B/gen/gitversion.h" 2>/dev/null || mv -f "$B/gen/gitversion.h.tmp" "$B/gen/gitversion.h"
rm -f "$B/gen/gitversion.h.tmp"

SOURCES="error buffer cmd config notify sdps trans usbhotplug version sdp fastboot zip fat tar rominfo http hidreport sparse bmap hid-libusb"
PKGS="libusb-1.0 libzstd tinyxml2 openssl"
DEP_CFLAGS="$(pkg-config --cflags $PKGS)"
DEP_LIBS="$(pkg-config --libs $PKGS) -lbz2 -lz -lpthread"
# UUUSSL: libuuu/CMakeLists.txt defines it when OpenSSL is found (it is, in this image).
COMMON="-std=c++14 -DUUUSSL -I$B/gen -I$SRC/libuuu $DEP_CFLAGS"

# build_lib <dir> <flags...>: compile every libuuu source into <dir>/libuuc_s.a
build_lib() {
  local dir="$1"; shift
  local flags="$*"
  printf '%s\n' $SOURCES | xargs -P "$MAYHEM_JOBS" -I{} \
    $CXX $COMMON $flags -c "$SRC/libuuu/{}.cpp" -o "$dir/{}.o"
  rm -f "$dir/libuuc_s.a"
  ar rcs "$dir/libuuc_s.a" $(printf "$dir/%s.o " $SOURCES)
}

# 1) libuuu with the fuzz flags (instrumented, ASan+UBSan halting, DWARF 3).
#    UBSan's nonnull-attribute check is relaxed for libuuu only: DataBuffer(void*, size_t)
#    (buffer.h) does memcpy(data(), p, 0) with data()==NULL for every empty buffer, a benign
#    pattern that otherwise aborts on any empty file/script before reaching a parser. ASan
#    and every other UBSan check stay on and halting.
build_lib "$B/fuzz" $SANITIZER_FLAGS -fno-sanitize=nonnull-attribute $DEBUG_FLAGS -fsanitize=fuzzer-no-link

# 2) harnesses: libFuzzer binary + standalone reproducer each
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.cc" -o "$B/fuzz/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/fuzz/standalone_main.o"
for h in fuzz_script fuzz_ls_file fuzz_auto_detect fuzz_bmap; do
  $CXX $COMMON $SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link -c "$SRC/mayhem/harnesses/$h.cpp" -o "$B/fuzz/$h.o"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/fuzz/$h.o" "$B/fuzz/lsan_off.o" \
    "$B/fuzz/libuuc_s.a" $DEP_LIBS -o "$B/bin/$h"
  $CXX $SANITIZER_FLAGS $DEBUG_FLAGS "$B/fuzz/$h.o" "$B/fuzz/standalone_main.o" "$B/fuzz/lsan_off.o" \
    "$B/fuzz/libuuc_s.a" $DEP_LIBS -o "$B/bin/$h-standalone"
done

# 3) the self-test (functional oracle) against a normal-flags libuuu
build_lib "$B/test" -O2 $COVERAGE_FLAGS
$CXX $COMMON -O2 $COVERAGE_FLAGS "$SRC/mayhem/selftest.cpp" "$B/test/libuuc_s.a" $DEP_LIBS -o "$B/bin/uuu_selftest"

ls -l "$B/bin"
