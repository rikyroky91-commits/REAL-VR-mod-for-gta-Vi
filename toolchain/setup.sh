#!/bin/bash
# Fetch and prepare the local toolchain under toolchain/ (everything it downloads or builds is git-ignored):
#   ps5-payload-sdk/   ps5-payload-dev SDK v0.50 - the loader payload (native/one/build.sh)
#   sdk285/            ps5-payload-dev SDK v0.42 + link stubs for libSceAgc / libSceAgcDriver - the module
#   bin/ps5-native-tool  the module's SCE link step (native/tool)
# Needs: curl, unzip, clang/clang++ (the x86_64-sie-ps5 target), ld.lld. Safe to run again.
set -euo pipefail
TC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ "$(uname -s)" = "Darwin" ] && command -v brew >/dev/null 2>&1; then
  LLVM_P="$(brew --prefix llvm 2>/dev/null || true)"
  LLD_P="$(brew --prefix lld 2>/dev/null || true)"
  [ -d "$LLVM_P/bin" ] && export PATH="$LLVM_P/bin:$PATH"
  [ -d "$LLD_P/bin" ] && export PATH="$LLD_P/bin:$PATH"
fi
CLANG_BIN="${PS5_CLANG:-$(command -v clang)}"
CLANGXX_BIN="${CXX:-$(command -v clang++)}"
LLD_BIN="${LLD:-$(command -v ld.lld)}"
REL=https://github.com/ps5-payload-dev/sdk/releases/download
SDK_V050_SHA256=2993a69e52fea04a32bf1753318fc60b3f918ab635bdf946870e7d1849557bb2
SDK_CRT_COMMIT=dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0
SDK_CRT_SHA256=f7c0c8f221c4634355576b4e12d83bda072df0f0614e77147828bc43c6cb1955
verify_sha256() {
  local file="$1" expected="$2" actual
  actual="$( (sha256sum "$file" 2>/dev/null || shasum -a 256 "$file") | awk '{print $1}')"
  [ "$actual" = "$expected" ] || { echo "FAIL: $file SHA-256 $actual, expected $expected" >&2; exit 1; }
}
fetch() { # <version> <dir> [sha256]
  [ -d "$TC/$2" ] && return 0
  mkdir -p "$TC/dl" "$TC/tmp-$2"
  curl -fsSL -o "$TC/dl/sdk-$1.zip" "$REL/$1/ps5-payload-sdk.zip"
  if [ -n "${3:-}" ]; then verify_sha256 "$TC/dl/sdk-$1.zip" "$3"; fi
  unzip -q "$TC/dl/sdk-$1.zip" -d "$TC/tmp-$2"
  mv "$TC/tmp-$2/ps5-payload-sdk" "$TC/$2"
  rmdir "$TC/tmp-$2"
}
rebuild_crt_14xx() { # Rebuild v0.50 CRT objects from dfcd88c5 (14.23/14.40/14.42 offsets + fixes)
  local sdk="$1" stamp="$1/.crt-commit"
  if [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$SDK_CRT_COMMIT" ]; then return 0; fi
  mkdir -p "$TC/dl" "$TC/tmp-crt"
  rm -rf "$TC/tmp-crt" && mkdir -p "$TC/tmp-crt"
  curl -fsSL -o "$TC/dl/sdk-crt-$SDK_CRT_COMMIT.tar.gz" \
    "https://github.com/ps5-payload-dev/sdk/archive/$SDK_CRT_COMMIT.tar.gz"
  verify_sha256 "$TC/dl/sdk-crt-$SDK_CRT_COMMIT.tar.gz" "$SDK_CRT_SHA256"
  tar -xzf "$TC/dl/sdk-crt-$SDK_CRT_COMMIT.tar.gz" -C "$TC/tmp-crt" \
    --strip-components=2 "sdk-$SDK_CRT_COMMIT/crt"
  local objs=()
  for src in "$TC/tmp-crt"/*.c "$TC/tmp-crt"/*.S; do
    [ -f "$src" ] || continue
    local obj="${src%.*}.o" extra=()
    case "$src" in *.S) extra=(-masm=intel) ;; esac
    "$sdk/bin/clang" -c -ffreestanding -fno-builtin -nostdlib -fPIC \
      -target x86_64-sie-ps5 -fno-plt -fno-stack-protector \
      -fvisibility-nodllstorageclass=default -Wall -Werror \
      -fms-extensions -Wno-microsoft-anon-tag -O1 \
      -isysroot "$sdk" -isystem "$sdk/target/include" \
      "${extra[@]}" -o "$obj" "$src"
    objs+=("$obj")
  done
  "$sdk/bin/ld.lld" -m elf_x86_64 -r -o "$TC/tmp-crt/crt1.o" "${objs[@]}"
  cp "$TC/tmp-crt/crt1.o" "$sdk/target/lib/crt1.o"
  for name in crti crtn crtbegin crtend crtbeginS crtendS; do
    rm -f "$TC/tmp-crt/$name.o"
    "$sdk/bin/llvm-ar" -rsc "$TC/tmp-crt/$name.o"
    cp "$TC/tmp-crt/$name.o" "$sdk/target/lib/$name.o"
  done
  printf '%s\n' "$SDK_CRT_COMMIT" > "$stamp"
  rm -rf "$TC/tmp-crt"
}
fetch v0.50 ps5-payload-sdk "$SDK_V050_SHA256"
rebuild_crt_14xx "$TC/ps5-payload-sdk"
if [ "${SKIP_MODULE_SDK:-0}" = 1 ]; then
  echo "payload SDK ready (v0.50 + CRT $SDK_CRT_COMMIT): $TC/ps5-payload-sdk"
  exit 0
fi
fetch v0.42 sdk285
# link stubs: the SDK has none for the two AGC libraries. They carry only the export names and the SONAME the SCE
# link step reads (toolchain/stubs/*.txt: what the driver archives and the module import); never deployed.
mkdir -p "$TC/dl"
for lib in libSceAgc libSceAgcDriver; do
  src="$TC/dl/stub-$lib.c"
  obj="$TC/dl/stub-$lib.o"
  sed 's/.*/__attribute__((visibility("default"))) void &(void){}/' "$TC/stubs/$lib.txt" > "$src"
  # -fno-visibility-from-dllstorageclass: the PS5 target otherwise hides every symbol not marked dllexport (clang 18:
  # stubs with no exports, every AGC call undefined at the module link)
  "$CLANG_BIN" --target=x86_64-sie-ps5 -fPIC -fvisibility=default -fno-visibility-from-dllstorageclass -c -o "$obj" "$src"
  "$LLD_BIN" -m elf_x86_64 --shared -soname="$lib.sprx" --hash-style=both -o "$TC/sdk285/target/lib/$lib.so" "$obj"
  rm -f "$src" "$obj"
done
# libScePad: the SDK's stub, made again with the Sense calls it lacks (toolchain/stubs/libScePad-extra.txt; the names are in
# the console's own library, by their NIDs: FW 14.42, 2026-12-30)
pad="$TC/sdk285/target/lib/libScePad.so"
"$(command -v llvm-nm || command -v nm)" -D --defined-only "$pad" | awk '{print $NF}' | sed 's/@.*//' > "$TC/dl/pad-names.txt"
[ "$(wc -l < "$TC/dl/pad-names.txt")" -gt 40 ] || { echo "FAIL: $pad gave no export names" >&2; exit 1; }
tr -d '\r' < "$TC/stubs/libScePad-extra.txt" | cat "$TC/dl/pad-names.txt" - | sort -u | grep . \
  | sed 's/.*/__attribute__((visibility("default"))) void &(void){}/' > "$TC/dl/stub-pad.c"
"$CLANG_BIN" --target=x86_64-sie-ps5 -fPIC -fvisibility=default -fno-visibility-from-dllstorageclass -c \
  -o "$TC/dl/stub-pad.o" "$TC/dl/stub-pad.c"
rm -f "$pad"
"$LLD_BIN" -m elf_x86_64 --shared -soname=libScePad.sprx --hash-style=both -o "$pad" "$TC/dl/stub-pad.o"
rm -f "$TC/dl/stub-pad.c" "$TC/dl/stub-pad.o" "$TC/dl/pad-names.txt"
mkdir -p "$TC/bin"
"$CLANGXX_BIN" -O2 -std=c++20 "$TC"/../native/tool/*.cpp -lz -o "$TC/bin/ps5-native-tool"
echo "toolchain ready: $TC (source toolchain/env.sh, or run toolchain/build-all.sh)"
