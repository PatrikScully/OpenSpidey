#!/usr/bin/env bash
set -euo pipefail

# Only the movie formats of the two games (Bink, PlayStation STR, and QuickTime
# for the Thor scene) and raw video / PCM output are needed.
repo_dir=$(cd "$(dirname "$0")/.." && pwd)
build_dir=${1:?Provide a build directory}
install_dir=${2:?Provide an install directory}
target=${3:-linux}
mkdir -p "$build_dir" "$install_dir"
build_dir=$(cd "$build_dir" && pwd)
install_dir=$(cd "$install_dir" && pwd)
archive=$("${SPIDEY_PYTHON:-python3}" "$repo_dir/packaging/download.py" ffmpeg "$build_dir/downloads")
archive=${archive%$'\r'}
if command -v cygpath >/dev/null 2>&1; then
  archive=$(cygpath -u "$archive")
fi
tar -xf "$archive" -C "$build_dir"
source_dir="$build_dir/ffmpeg-8.0.1"
cd "$source_dir"
platform_args=()
if [[ "$target" == windows ]]; then
  platform_args+=(--target-os=mingw32 --arch=x86 --cc=gcc --cxx=g++ --disable-pthreads --enable-w32threads)
elif [[ "$target" == windows-cross ]]; then
  platform_args+=(--target-os=mingw32 --arch=x86 --cross-prefix=i686-w64-mingw32- --enable-cross-compile --disable-pthreads --enable-w32threads)
fi
./configure --prefix="$install_dir" --disable-autodetect --disable-everything \
  --disable-doc --disable-debug --disable-network --disable-x86asm \
  --disable-shared --enable-static --disable-avdevice \
  --disable-ffplay --disable-ffprobe --enable-ffmpeg \
  --enable-zlib \
  --enable-decoder=bink,binkaudio_dct,binkaudio_rdft,mdec,adpcm_xa,svq1,adpcm_ima_qt \
  --enable-demuxer=bink,str,mov --enable-protocol=file,pipe \
  --enable-encoder=rawvideo,pcm_s16le --enable-muxer=rawvideo,pcm_s16le \
  --enable-filter=aformat,aresample,format,scale,null,anull \
  "${platform_args[@]}"
# configure only warns about a name it does not know, so check the result.
# "str" is the PlayStation STR demuxer (libavformat/psxstr.c).
for part in BINK_DEMUXER STR_DEMUXER BINK_DECODER BINKAUDIO_DCT_DECODER \
  BINKAUDIO_RDFT_DECODER MDEC_DECODER ADPCM_XA_DECODER \
  MOV_DEMUXER SVQ1_DECODER ADPCM_IMA_QT_DECODER; do
  if ! grep -q "^#define CONFIG_$part 1" config_components.h; then
    echo "ffmpeg was configured without $part" >&2
    exit 1
  fi
done
# The Thor scene has a compressed header.
if ! grep -q "^#define CONFIG_ZLIB 1" config.h; then
  echo "ffmpeg was configured without zlib" >&2
  exit 1
fi
make -j"${SPIDEY_BUILD_JOBS:-8}"
make install
mkdir -p "$install_dir/share/openspidey/ffmpeg"
cp COPYING.LGPLv2.1 "$install_dir/share/openspidey/ffmpeg/"
cp "$archive" "$install_dir/share/openspidey/ffmpeg/"
cp ffbuild/config.log config.h "$install_dir/share/openspidey/ffmpeg/"
cp "$repo_dir/packaging/build_ffmpeg.sh" "$install_dir/share/openspidey/ffmpeg/"

mkdir -p "$install_dir/share/openspidey/ffmpeg/packaging"
cp "$repo_dir/packaging/build_ffmpeg.sh" "$repo_dir/packaging/download.py" "$repo_dir/packaging/versions.json" "$install_dir/share/openspidey/ffmpeg/packaging/"
