#!/bin/sh
# Build and run the FreeType atlas overflow checks.
# The checks exit 1 while the glyph copy writes past the atlas.
set -eu

cd "$(dirname "$0")"
ROOT="$(cd ../../.. && pwd)"
STUBS="$PWD/stubs"
OUT="${TMPDIR:-/tmp}/glyph_atlas_overflow_test"

cc -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter \
	-I "$STUBS" \
	-I "$ROOT/plugins/text-freetype2" \
	-I "$ROOT/libobs" \
	$(pkg-config --cflags freetype2 fontconfig) \
	-o "$OUT" \
	glyph_atlas_overflow_test.c \
	"$ROOT/plugins/text-freetype2/text-functionality.c" \
	"$ROOT/plugins/text-freetype2/find-font-unix.c" \
	$(pkg-config --libs freetype2 fontconfig)

export OBS_FT2_FONT_SCRIPT="$PWD/gen_wide_glyph_font.py"
set +e
"$OUT"
status=$?
set -e
rm -f "$OUT"
exit "$status"
