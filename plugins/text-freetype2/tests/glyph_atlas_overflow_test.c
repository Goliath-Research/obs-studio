/*
 * Spec for the FreeType text atlas copy.
 *
 * These checks fail while cache_glyphs/rasterize write a glyph that is wider
 * than the atlas. They pass once that copy stays inside the allocation.
 *
 * The copy under test is the one in text-functionality.c. This file does not
 * reimplement it. Font lookup is the plugin's get_font_path (find-font-unix.c),
 * which asks fontconfig for the family named by the scene's font.face setting.
 * The face is opened and sized the same way ft2_source_update does before
 * cache_standard_glyphs and cache_glyphs.
 */

#include "find-font.h"
#include "text-freetype2.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* Plugin atlas size from text-freetype2.c. cache_glyphs reads these globals. */
uint32_t texbuf_w = 2048, texbuf_h = 2048;

FT_Library ft2_lib;

static int failures;

void blog(int log_level, const char *format, ...)
{
	va_list args;

	(void)log_level;
	va_start(args, format);
	vfprintf(stderr, format, args);
	fputc('\n', stderr);
	va_end(args);
}

void *bmalloc(size_t size)
{
	return malloc(size ? size : 1);
}

void bfree(void *ptr)
{
	free(ptr);
}

void obs_enter_graphics(void) {}
void obs_leave_graphics(void) {}

void gs_matrix_push(void) {}
void gs_matrix_pop(void) {}
void gs_matrix_identity(void) {}
void gs_matrix_translate3f(float x, float y, float z)
{
	(void)x;
	(void)y;
	(void)z;
}

void draw_uv_vbuffer(gs_vertbuffer_t *vbuf, gs_texture_t *tex, gs_effect_t *effect, uint32_t num_verts, bool use_color)
{
	(void)vbuf;
	(void)tex;
	(void)effect;
	(void)num_verts;
	(void)use_color;
}

gs_texture_t *gs_texture_create(uint32_t width, uint32_t height, enum gs_color_format color_format, uint32_t levels,
				const uint8_t **data, uint32_t flags)
{
	(void)width;
	(void)height;
	(void)color_format;
	(void)levels;
	(void)data;
	(void)flags;
	return NULL;
}

void gs_texture_destroy(gs_texture_t *tex)
{
	(void)tex;
}

void gs_vertexbuffer_destroy(gs_vertbuffer_t *vertbuffer)
{
	(void)vertbuffer;
}

void gs_vertexbuffer_flush(gs_vertbuffer_t *vertbuffer)
{
	(void)vertbuffer;
}

struct gs_vb_data *gs_vertexbuffer_get_data(const gs_vertbuffer_t *vertbuffer)
{
	(void)vertbuffer;
	return NULL;
}

gs_vertbuffer_t *create_uv_vbuffer(uint32_t num_verts, bool add_color)
{
	(void)num_verts;
	(void)add_color;
	return NULL;
}

FILE *os_fopen(const char *path, const char *mode)
{
	return fopen(path, mode);
}

size_t os_utf8_to_wcs(const char *str, size_t len, wchar_t *dst, size_t dst_size)
{
	(void)str;
	(void)len;
	(void)dst;
	(void)dst_size;
	fprintf(stderr, "os_utf8_to_wcs was not part of this test\n");
	abort();
}

size_t os_utf8_to_wcs_ptr(const char *str, size_t len, wchar_t **pstr)
{
	(void)str;
	(void)len;
	(void)pstr;
	fprintf(stderr, "os_utf8_to_wcs_ptr was not part of this test\n");
	abort();
}

#define FAMILY "ObsWideGlyph"
#define ATTACK_PIXEL_SIZE 1024
#define FITTING_PIXEL_SIZE 16
#define GUARD_BYTES 16384
#define GUARD_FILL 0xA5

struct atlas_buf {
	uint8_t *block;
	size_t atlas_bytes;
};

static struct atlas_buf alloc_atlas(void)
{
	struct atlas_buf buf;

	buf.atlas_bytes = (size_t)texbuf_w * (size_t)texbuf_h;
	buf.block = calloc(1, buf.atlas_bytes + GUARD_BYTES);
	if (!buf.block) {
		perror("calloc");
		exit(2);
	}
	memset(buf.block + buf.atlas_bytes, GUARD_FILL, GUARD_BYTES);
	return buf;
}

static void free_source(struct ft2_source *src)
{
	uint32_t i;

	if (!src)
		return;
	for (i = 0; i < num_cache_slots; i++)
		free(src->cacheglyphs[i]);
	free(src->texbuf);
	free(src);
}

static struct ft2_source *new_source(FT_Face face, bool antialiasing, struct atlas_buf buf)
{
	struct ft2_source *src = calloc(1, sizeof(*src));

	if (!src) {
		perror("calloc");
		exit(2);
	}
	src->font_face = face;
	src->antialiasing = antialiasing;
	src->texbuf = buf.block;
	return src;
}

/* init_font + the pixel size and charmap selection in ft2_source_update. */
static FT_Face open_face(const char *path, FT_Long index, uint16_t pixel_size)
{
	FT_Face face = NULL;

	if (FT_New_Face(ft2_lib, path, index, &face) != 0) {
		fprintf(stderr, "FT_New_Face failed for %s\n", path);
		exit(2);
	}
	if (FT_Set_Pixel_Sizes(face, 0, pixel_size) != 0) {
		fprintf(stderr, "FT_Set_Pixel_Sizes(%u) failed\n", pixel_size);
		exit(2);
	}
	if (FT_Select_Charmap(face, FT_ENCODING_UNICODE) != 0) {
		fprintf(stderr, "FT_Select_Charmap failed\n");
		exit(2);
	}
	return face;
}

static size_t guard_mismatch(const struct atlas_buf *buf, uint8_t *first_value)
{
	size_t i;
	size_t n = 0;

	for (i = 0; i < GUARD_BYTES; i++) {
		if (buf->block[buf->atlas_bytes + i] != GUARD_FILL) {
			if (n == 0 && first_value)
				*first_value = buf->block[buf->atlas_bytes + i];
			n++;
		}
	}
	return n;
}

static size_t nonzero_atlas_bytes(const struct atlas_buf *buf)
{
	size_t i, n = 0;

	for (i = 0; i < buf->atlas_bytes; i++) {
		if (buf->block[i] != 0)
			n++;
	}
	return n;
}

static void expect_no_overflow(const char *name, const struct atlas_buf *buf)
{
	uint8_t first = 0;
	size_t n = guard_mismatch(buf, &first);

	if (n == 0) {
		printf("PASS %s: copy stayed inside the %ux%u atlas\n", name, texbuf_w, texbuf_h);
		fflush(stdout);
		return;
	}
	failures++;
	fprintf(stderr,
		"FAIL %s: wrote %zu byte(s) past the %zu-byte atlas; first past-end byte is %u\n",
		name, n, buf->atlas_bytes, first);
}

static void check_wide_glyph(const char *name, bool antialiasing, bool standard_cache, const char *font_path,
			     FT_Long index)
{
	struct atlas_buf buf = alloc_atlas();
	FT_Face face = open_face(font_path, index, ATTACK_PIXEL_SIZE);
	struct ft2_source *src = new_source(face, antialiasing, buf);
	wchar_t text[] = L"a";

	/*
	 * Scene load calls cache_standard_glyphs, which starts with 'a'.
	 * The text and file-reload paths call cache_glyphs on the source text.
	 */
	if (standard_cache)
		cache_standard_glyphs(src);
	else
		cache_glyphs(src, text);

	expect_no_overflow(name, &buf);

	FT_Done_Face(face);
	free_source(src);
}

static void check_fitting_glyph(const char *font_path, FT_Long index)
{
	struct atlas_buf buf = alloc_atlas();
	FT_Face face = open_face(font_path, index, FITTING_PIXEL_SIZE);
	struct ft2_source *src = new_source(face, true, buf);
	size_t drawn;

	cache_standard_glyphs(src);
	expect_no_overflow("fitting glyph stays inside the atlas", &buf);
	drawn = nonzero_atlas_bytes(&buf);
	if (drawn == 0) {
		failures++;
		fprintf(stderr, "FAIL fitting glyph: atlas is still empty, so the copy did not run\n");
	} else {
		printf("PASS fitting glyph: %zu atlas byte(s) written and the guard is intact\n", drawn);
	}

	FT_Done_Face(face);
	free_source(src);
}

static int install_font(char *font_file, size_t font_file_len)
{
	char home[256];
	char data_home[320];
	char cmd[768];
	const char *script;
	int n;

	n = snprintf(home, sizeof(home), "/tmp/obs-ft2-atlas-test-%d", (int)getpid());
	if (n < 0 || (size_t)n >= sizeof(home))
		return -1;
	if (setenv("HOME", home, 1) != 0)
		return -1;
	if (unsetenv("FONTCONFIG_FILE") != 0 || unsetenv("FONTCONFIG_PATH") != 0)
		return -1;

	/* fonts.conf lists <dir prefix="xdg">fonts</dir>. prefix "xdg" is $XDG_DATA_HOME
	 * or ~/.local/share, and the element appends /fonts. */
	n = snprintf(data_home, sizeof(data_home), "%s/.local/share", home);
	if (n < 0 || (size_t)n >= sizeof(data_home))
		return -1;
	if (setenv("XDG_DATA_HOME", data_home, 1) != 0)
		return -1;

	n = snprintf(cmd, sizeof(cmd), "mkdir -p '%s/fonts'", data_home);
	if (n < 0 || (size_t)n >= sizeof(cmd) || system(cmd) != 0)
		return -1;

	script = getenv("OBS_FT2_FONT_SCRIPT");
	if (!script)
		script = "plugins/text-freetype2/tests/gen_wide_glyph_font.py";
	n = snprintf(font_file, font_file_len, "%s/fonts/ObsWideGlyph.ttf", data_home);
	if (n < 0 || (size_t)n >= font_file_len)
		return -1;
	n = snprintf(cmd, sizeof(cmd), "python3 '%s' '%s'", script, font_file);
	if (n < 0 || (size_t)n >= sizeof(cmd) || system(cmd) != 0)
		return -1;
	return 0;
}

int main(void)
{
	char installed[512];
	FT_Long index = -1;
	const char *resolved;
	char resolved_copy[512];

	if (install_font(installed, sizeof(installed)) != 0) {
		fprintf(stderr, "could not install the test font under the user font directory\n");
		return 2;
	}

	if (FT_Init_FreeType(&ft2_lib) != 0) {
		fprintf(stderr, "FT_Init_FreeType failed\n");
		return 2;
	}

	/*
	 * Same arguments ft2_source_update passes to init_font: family from
	 * font.face, pixel size, style, and flags. Empty style and flags 0 are
	 * the source defaults.
	 */
	resolved = get_font_path(FAMILY, ATTACK_PIXEL_SIZE, "", 0, &index);
	if (!resolved) {
		fprintf(stderr, "get_font_path did not resolve family %s\n", FAMILY);
		return 2;
	}
	snprintf(resolved_copy, sizeof(resolved_copy), "%s", resolved);
	if (strcmp(resolved_copy, installed) != 0) {
		fprintf(stderr, "fontconfig resolved %s to %s, not the installed font %s\n", FAMILY, resolved_copy,
			installed);
		return 2;
	}
	printf("fontconfig resolved %s -> %s index %ld\n", FAMILY, resolved_copy, (long)index);
	fflush(stdout);

	check_wide_glyph("cache_standard_glyphs antialiased 'a'", true, true, resolved_copy, index);
	check_wide_glyph("cache_glyphs mono 'a'", false, false, resolved_copy, index);
	check_fitting_glyph(resolved_copy, index);

	FT_Done_FreeType(ft2_lib);
	return failures ? 1 : 0;
}
