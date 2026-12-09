/* Test-only stand-in for obs-module.h so the plugin sources compile without a
 * generated libobs build. Declarations match the calls in text-functionality.c.
 * Graphics entry points are defined by the test and are not the code under test.
 */
#pragma once

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "util/bmem.h"

struct vec2 {
	float x, y;
};

struct vec3 {
	float x, y, z;
};

static inline void vec2_set(struct vec2 *dst, float x, float y)
{
	dst->x = x;
	dst->y = y;
}

static inline void vec3_set(struct vec3 *dst, float x, float y, float z)
{
	dst->x = x;
	dst->y = y;
	dst->z = z;
}

struct gs_tvertarray {
	void *array;
	size_t width;
};

struct gs_vb_data {
	size_t num;
	struct vec3 *points;
	struct vec3 *normals;
	struct vec3 *tangents;
	uint32_t *colors;
	size_t num_tex;
	struct gs_tvertarray *tvarray;
};

typedef struct gs_texture gs_texture_t;
typedef struct gs_vertbuffer gs_vertbuffer_t;
typedef struct gs_effect gs_effect_t;
typedef struct obs_source obs_source_t;

enum gs_color_format {
	GS_A8 = 1,
};

#define OBS_FONT_BOLD (1 << 0)
#define OBS_FONT_ITALIC (1 << 1)

void gs_matrix_push(void);
void gs_matrix_pop(void);
void gs_matrix_identity(void);
void gs_matrix_translate3f(float x, float y, float z);

void obs_enter_graphics(void);
void obs_leave_graphics(void);

gs_texture_t *gs_texture_create(uint32_t width, uint32_t height, enum gs_color_format color_format, uint32_t levels,
				const uint8_t **data, uint32_t flags);
void gs_texture_destroy(gs_texture_t *tex);
void gs_vertexbuffer_destroy(gs_vertbuffer_t *vertbuffer);
void gs_vertexbuffer_flush(gs_vertbuffer_t *vertbuffer);
struct gs_vb_data *gs_vertexbuffer_get_data(const gs_vertbuffer_t *vertbuffer);
