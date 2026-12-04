#!/usr/bin/env bash
# Builds a self-contained Windows release and the one-click installer.
# Run from an MSYS2 UCRT64 shell at the repo root (CI uses this same script):
#
#     scripts/package-windows.sh            # version from CMakeLists
#     VERSION=2.1.0 scripts/package-windows.sh
#
# Output:
#     dist/SubtitleGeneratorAI-Setup-<version>.exe       (installer)
#     dist/SubtitleGeneratorAI-Windows-<version>-portable.zip
#
# The result needs nothing pre-installed on the user's PC: Qt, the compiler
# runtime, whisper.cpp/ggml (DLLs, one CPU backend per x86 generation) and
# FFmpeg are all bundled.
set -euo pipefail
cd "$(dirname "$0")/.."

VERSION="${VERSION:-$(sed -n 's/^project(SubtitleGeneratorAI VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)}"
BUILD_DIR="${BUILD_DIR:-build-release}"
BIN="$BUILD_DIR/bin"
CACHE="${CACHE_DIR:-.cache}"
echo "==> Subtitle Generator AI $VERSION"

step() { echo; echo "==> $*"; }

# ---------------------------------------------------------------- whisper.cpp
# third_party/whisper.cpp is a gitlink without a .gitmodules entry, so fetch
# the exact pinned commit when the folder is empty.
if [[ ! -f third_party/whisper.cpp/CMakeLists.txt ]]; then
  # MSYS2 often has no git of its own; Git for Windows works just as well.
  GIT="$(command -v git || true)"
  [[ -n "$GIT" ]] || GIT="/c/Program Files/Git/cmd/git.exe"
  COMMIT="$("$GIT" ls-tree HEAD third_party/whisper.cpp | awk '{print $3}')"
  [[ -n "$COMMIT" ]] || { echo "ERROR: cannot read the pinned whisper.cpp commit" >&2; exit 1; }
  step "Fetching whisper.cpp @ $COMMIT"
  mkdir -p "$CACHE" third_party/whisper.cpp
  TARBALL="$CACHE/whisper-$COMMIT.tar.gz"
  [[ -s "$TARBALL" ]] || curl -fL --retry 3 -o "$TARBALL" \
    "https://github.com/ggml-org/whisper.cpp/archive/$COMMIT.tar.gz"
  tar -xzf "$TARBALL" -C third_party/whisper.cpp --strip-components=1
fi

# ------------------------------------------------------------- GPU backend
# Vulkan by default: it runs on NVIDIA, AMD and Intel GPUs with nothing but
# the normal graphics driver (no CUDA Toolkit needed), and falls back to the
# CPU on PCs without a Vulkan-capable GPU. CUDA cannot be built with this
# MinGW toolchain (nvcc needs MSVC). Use GPU_BACKEND=none for a CPU-only build.
GPU_BACKEND="${GPU_BACKEND:-vulkan}"
echo "    GPU backend: $GPU_BACKEND"
if [[ "$GPU_BACKEND" == vulkan ]]; then
  missing=()
  command -v glslc >/dev/null 2>&1 || missing+=(mingw-w64-ucrt-x86_64-shaderc)
  [[ -f "${MINGW_PREFIX:-/ucrt64}/include/vulkan/vulkan.h" ]] \
    || missing+=(mingw-w64-ucrt-x86_64-vulkan-headers mingw-w64-ucrt-x86_64-vulkan-loader)
  [[ -d "${MINGW_PREFIX:-/ucrt64}/include/spirv" ]] \
    || missing+=(mingw-w64-ucrt-x86_64-spirv-headers)
  if (( ${#missing[@]} )); then
    echo "ERROR: the Vulkan GPU build needs: pacman -S ${missing[*]}" >&2
    echo "       (or run with GPU_BACKEND=none for a CPU-only build)" >&2
    exit 1
  fi
fi

# ---------------------------------------------------------------------- build
step "Configuring"
# GGML_DYNAMIC_BACKENDS: ggml-cpu-<variant>.dll for every x86 generation, the
# best one picked at runtime, so the app never dies with "illegal
# instruction" on older processors (and the GPU backend is its own DLL).
cmake -S . -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DUSE_BUNDLED_WHISPER=ON \
  -DGGML_DYNAMIC_BACKENDS=ON \
  -DGPU_BACKEND="$GPU_BACKEND" \
  -DAPP_VERSION="$VERSION"

step "Building"
cmake --build "$BUILD_DIR" -j

# The backends are loaded at runtime, so a missing one would only show when a
# user presses Start. The x64/sse42 variants are the ones older CPUs need.
for f in libwhisper.dll ggml.dll ggml-base.dll ggml-cpu-x64.dll \
         ggml-cpu-sse42.dll ggml-cpu-haswell.dll; do
  [[ -f "$BIN/$f" ]] || { echo "ERROR: $BIN/$f was not built" >&2; exit 1; }
done
if [[ "$GPU_BACKEND" == vulkan && ! -f "$BIN/ggml-vulkan.dll" ]]; then
  echo "ERROR: $BIN/ggml-vulkan.dll was not built" >&2
  exit 1
fi

# --------------------------------------------------------------------- deploy
step "Bundling Qt and runtime DLLs"
bash ./deploy.sh "$BIN/SubtitleGeneratorAI.exe"
# ldd resolves vulkan-1.dll to System32 on PCs with a GPU driver, so deploy.sh
# skips it. Ship the loader anyway: without it the app would not even start on
# a PC with no Vulkan driver (it then simply runs on the CPU).
if [[ "$GPU_BACKEND" == vulkan ]]; then
  cp -f "${MINGW_PREFIX:-/ucrt64}/bin/vulkan-1.dll" "$BIN/"
fi

# --------------------------------------------------------------------- ffmpeg
# The app looks for ffmpeg/ffprobe in <app>/bin first (FfmpegLocator).
step "Bundling FFmpeg"
mkdir -p "$CACHE" "$BIN/bin"
FFZIP="${FFMPEG_ZIP:-}"
if [[ -z "$FFZIP" ]]; then
  FFZIP="$CACHE/ffmpeg-win64-shared.zip"
  if [[ ! -s "$FFZIP" ]]; then
    # Newest stable-branch GPL build (names rotate with each release). The
    # "shared" flavour keeps the codecs in DLLs used by both ffmpeg and
    # ffprobe, about half the size of two static executables.
    AUTH=()
    [[ -n "${GH_TOKEN:-}" ]] && AUTH=(-H "Authorization: Bearer $GH_TOKEN")
    URL="$(curl -fsSL "${AUTH[@]}" https://api.github.com/repos/BtbN/FFmpeg-Builds/releases/latest \
            | grep -oE 'https://[^"]*ffmpeg-n[0-9.]+-latest-win64-gpl-shared-[0-9.]+\.zip' \
            | sort -V | tail -1 || true)"
    [[ -n "$URL" ]] || URL="https://www.gyan.dev/ffmpeg/builds/ffmpeg-release-essentials.zip"
    echo "    $URL"
    curl -fL --retry 3 -o "$FFZIP.part" "$URL"
    mv "$FFZIP.part" "$FFZIP"
  fi
fi
FFTMP="$CACHE/ffmpeg-extract"
rm -rf "$FFTMP" && mkdir -p "$FFTMP"
# MSYS2 has no unzip by default; PowerShell's archiver is always there.
powershell.exe -NoProfile -Command \
  "Expand-Archive -LiteralPath '$(cygpath -w "$FFZIP")' -DestinationPath '$(cygpath -w "$FFTMP")' -Force"
rm -rf "$BIN/bin" && mkdir -p "$BIN/bin"
for tool in ffmpeg ffprobe; do
  src="$(find "$FFTMP" -type f -iname "$tool.exe" | head -1)"
  [[ -n "$src" ]] || { echo "ERROR: $tool.exe not in $FFZIP" >&2; exit 1; }
  cp "$src" "$BIN/bin/"
done
# Codec DLLs of a shared build (a static build simply has none).
find "$(dirname "$src")" -maxdepth 1 -iname '*.dll' -exec cp {} "$BIN/bin/" \;
lic="$(find "$FFTMP" -maxdepth 3 -type f -iname 'LICENSE*' | head -1)"
[[ -n "$lic" ]] && cp "$lic" "$BIN/bin/FFMPEG-LICENSE.txt"
rm -rf "$FFTMP"

# ------------------------------------------------------------- self-check
step "Checking the bundle runs without MSYS2"
# ldd resolves through this shell's PATH, so a DLL counts as missing only if
# it lives in MSYS2 and no copy with that name ships next to the exe.
leaks="$(find "$BIN" -iname '*.exe' -o -iname '*.dll' | while read -r f; do
           ldd "$f" 2>/dev/null | grep -iE '/(ucrt64|mingw64|clang64)/bin/' \
             | awk '{print $1}' || true
         done | sort -u | while read -r name; do
           [[ -f "$BIN/$name" ]] || echo "$name"
         done)"
if [[ -n "$leaks" ]]; then
  echo "ERROR: these DLLs would be missing on a clean PC:" >&2
  echo "$leaks" >&2
  exit 1
fi
echo "    OK - every dependency is inside $BIN"

# ------------------------------------------------------------- packages
mkdir -p dist
step "Portable zip"
ZIP="dist/SubtitleGeneratorAI-Windows-$VERSION-portable.zip"
rm -f "$ZIP"
powershell.exe -NoProfile -Command \
  "Compress-Archive -Path '$(cygpath -w "$BIN")\\*' -DestinationPath '$(cygpath -w "$PWD/$ZIP")' -Force"

step "Installer"
ISCC="${ISCC:-}"
for c in "/c/Program Files (x86)/Inno Setup 6/ISCC.exe" "/c/Program Files/Inno Setup 6/ISCC.exe"; do
  [[ -z "$ISCC" && -x "$c" ]] && ISCC="$c"
done
if [[ -z "$ISCC" ]]; then
  echo "Inno Setup 6 not found - skipping installer (https://jrsoftware.org/isdl.php)"
  exit 0
fi
# The installer's file-version fields need a plain number:
# "2.0-dev.abc1234" -> "2.0", "v2.1.0" -> "2.1.0".
NUMERIC_VERSION="$(grep -oE '^[0-9]+(\.[0-9]+){0,3}' <<<"${VERSION#[vV]}" || true)"
"$ISCC" //Q "//DMyAppVersion=$VERSION" "//DMyAppNumericVersion=${NUMERIC_VERSION:-0.0}" \
  "//DMyAppSourceDir=$BUILD_DIR\\bin" installer.iss
mv -f "installer_output/SubtitleGeneratorAI_Setup.exe" "dist/SubtitleGeneratorAI-Setup-$VERSION.exe"

echo
echo "Done:"
ls -lh dist/
