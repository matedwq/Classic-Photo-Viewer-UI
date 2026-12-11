#!/usr/bin/env bash
# Test-only FFmpeg 7.1.1, fixed archive hash, no install or runtime dependency.
set -euo pipefail
[[ $# == 1 ]]
build=$(realpath "$1")
root=$(pwd)
sdk="$build/hevc-quant-sdk"
mkdir -p "$sdk"
cd "$sdk"
version=7.1.1
archive="ffmpeg-$version.tar.xz"
url="https://ffmpeg.org/releases/$archive"
hash=733984395e0dbbe5c046abda2dc49a5544e7e0e1e2366bba849222ae9e3a03b1
curl --fail --location --retry 3 --connect-timeout 20 --max-time 300 "$url" -o "$archive"
printf '%s  %s\n' "$hash" "$archive" | sha256sum --check
printf '%s\n%s  %s\n' "$url" "$hash" "$archive" > provenance.txt
tar -xf "$archive"
cd "ffmpeg-$version"
# Only trace signed levels after sign hiding and before inverse quantization.
# A changed upstream anchor fails explicitly rather than fabricating an oracle.
python3 - <<'PY'
from pathlib import Path
p=Path("libavcodec/hevc/cabac.c")
s=p.read_text()
anchor="coeff_sign_flag <<= 1;"
assert s.count(anchor)==1, "unexpected reference trace anchor"
s="#include <stdio.h>\n"+s.replace(anchor,anchor+'''
            fprintf(stderr, "CPVQ %d %d %d %d %d %d %lld\\n",
                    c_idx, x0, y0, log2_trafo_size, x_c, y_c,
                    (long long)trans_coeff_level);
''')
anchor2="coeffs[y_c * trafo_size + x_c] = trans_coeff_level;"
assert s.count(anchor2)==1, "unexpected reference dequant trace anchor"
s=s.replace(anchor2,anchor2+'''
            fprintf(stderr, "CPVD %d %d %d %d %d %d %lld %d\\n",
                    c_idx, x0, y0, log2_trafo_size, x_c, y_c,
                    (long long)trans_coeff_level, qp);
''')
anchor3="s->hevcdsp.add_residual[log2_trafo_size-2](dst, coeffs, stride);"
assert s.count(anchor3)==1, "unexpected reference spatial residual anchor"
s=s.replace(anchor3,'''
    fprintf(stderr, "CPVT %d %d %d %d", c_idx, x0, y0, log2_trafo_size);
    for (int cpv_i=0; cpv_i<trafo_size*trafo_size; ++cpv_i)
        fprintf(stderr, " %d", (int)coeffs[cpv_i]);
    fputc('\\n', stderr);
    '''+anchor3)
p.write_text(s)
p=Path("libavcodec/hevc/pred_template.c")
s=p.read_text()
anchor="// Filtering process"
assert s.count(anchor)==1,"unexpected prediction filtering anchor"
before,after=s.split(anchor,1)
anchor2="switch (mode) {"
assert anchor2 in after,"unexpected prediction dispatch anchor"
s="#include <stdio.h>\n"+before+'''
    fprintf(stderr, "CPVE %d %d %d %d %d %d %d %d", BIT_DEPTH, log2_size,
            c_idx, mode, sps->strong_intra_smoothing_enabled,
            sps->intra_smoothing_disabled, x0, y0);
    for (int cpv_j = 2*size-1; cpv_j >= 0; --cpv_j)
        fprintf(stderr, " %d", (int)left[cpv_j]);
    fprintf(stderr, " %d", (int)top[-1]);
    for (int cpv_j = 0; cpv_j < 2*size; ++cpv_j)
        fprintf(stderr, " %d", (int)top[cpv_j]);
    fputc('\\n', stderr);
'''+anchor+after.replace(anchor2,'''
    fprintf(stderr, "CPVF %d %d %d %d %d %d %d %d", BIT_DEPTH, log2_size,
            c_idx, mode, sps->strong_intra_smoothing_enabled,
            sps->intra_smoothing_disabled, x0, y0);
    for (int cpv_j = 2*size-1; cpv_j >= 0; --cpv_j)
        fprintf(stderr, " %d", (int)left[cpv_j]);
    fprintf(stderr, " %d", (int)top[-1]);
    for (int cpv_j = 0; cpv_j < 2*size; ++cpv_j)
        fprintf(stderr, " %d", (int)top[cpv_j]);
    fputc('\\n', stderr);
'''+anchor2,1)
anchor3="\n}\n\n#define INTRA_PRED(size)"
assert s.count(anchor3)==1,"unexpected prediction output anchor"
s=s.replace(anchor3,'''
    fprintf(stderr, "CPVP %d %d %d %d %d %d", BIT_DEPTH, log2_size, c_idx, mode, x0, y0);
    for (int cpv_y=0; cpv_y<size; ++cpv_y)
        for (int cpv_x=0; cpv_x<size; ++cpv_x)
            fprintf(stderr, " %d", (int)src[cpv_y*stride+cpv_x]);
    fputc('\\n', stderr);
'''+anchor3)
p.write_text(s)
# Only the opt-in picture deblock oracle suppresses SAO, after syntax parsing.
# Ordinary reference runs retain original SAO and all previous trace gates.
import re
p=Path("libavcodec/hevc/filter.c")
s=p.read_text()
pattern=r"(static void sao_filter_CTB\s*\([^{}]*\)\s*\{)"
assert len(re.findall(pattern,s))==1,"unexpected SAO function anchor"
s="#include <stdlib.h>\n"+re.sub(pattern,lambda m:m[0]+'\n    if (getenv("CPV_TEST_SKIP_SAO")) return;\n',s,count=1)
p.write_text(s)
PY
sha256sum libavcodec/hevc/cabac.c libavcodec/hevc/pred_template.c libavcodec/hevc/filter.c >> "$sdk/provenance.txt"
./configure --disable-everything --disable-programs --disable-doc --disable-debug \
  --disable-network --disable-autodetect --disable-x86asm --disable-shared --enable-static \
  --disable-avdevice --disable-avformat --disable-avfilter --disable-swscale \
  --disable-swresample --disable-postproc --enable-decoder=hevc
make -j4 libavcodec/libavcodec.a libavutil/libavutil.a
cc -std=c11 -O2 -I. "$root/tests/hevc_ffmpeg_trace_driver.c" \
  libavcodec/libavcodec.a libavutil/libavutil.a -lm -pthread -ldl -latomic \
  -o "$build/hevc_ffmpeg_quant_oracle"
ldd "$build/hevc_ffmpeg_quant_oracle" | tee "$sdk/oracle-ldd.txt"
! grep -F 'not found' "$sdk/oracle-ldd.txt"
sha256sum "$build/hevc_ffmpeg_quant_oracle" >> "$sdk/provenance.txt"

# Separate reference DSP driver: no instrumentation required in transform routines.
cc -std=c11 -O2 -I. "$root/tests/hevc_ffmpeg_transform_vectors.c" \
  libavcodec/libavcodec.a libavutil/libavutil.a -lm -pthread -ldl -latomic \
  -o "$build/hevc_ffmpeg_transform_vectors"
sha256sum "$build/hevc_ffmpeg_transform_vectors" >> "$sdk/provenance.txt"

# Prepared-edge intra reference kernels, same pinned test SDK.
cc -std=c11 -O2 -I. "$root/tests/hevc_ffmpeg_intra_vectors.c" \
  libavcodec/libavcodec.a libavutil/libavutil.a -lm -pthread -ldl -latomic \
  -o "$build/hevc_ffmpeg_intra_vectors"
sha256sum "$build/hevc_ffmpeg_intra_vectors" >> "$sdk/provenance.txt"

# Scalar deblock DSP oracle; canonical test vectors, no native code linked.
cc -std=c11 -O2 -I. "$root/tests/hevc_ffmpeg_deblock_vectors.c" \
  libavcodec/libavcodec.a libavutil/libavutil.a -lm -pthread -ldl -latomic \
  -o "$build/hevc_ffmpeg_deblock_vectors"
sha256sum "$build/hevc_ffmpeg_deblock_vectors" >> "$sdk/provenance.txt"

# Test-only SAO DSP adapter.
cc -std=c11 -O2 -I. "$root/tests/hevc_ffmpeg_sao_vectors.c" \
  libavcodec/libavcodec.a libavutil/libavutil.a -lm -pthread -ldl -latomic \
  -o "$build/hevc_ffmpeg_sao_vectors"
sha256sum "$build/hevc_ffmpeg_sao_vectors" >> "$sdk/provenance.txt"
