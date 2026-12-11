/**************************************************************************/
/*  hxgodot_abi.h                                                         */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HXGODOT_ABI_VERSION 6

#if defined(_WIN32)
#define HXGODOT_EXPORT __declspec(dllexport)
#else
#define HXGODOT_EXPORT __attribute__((visibility("default")))
#endif

enum HxValueType {
	HXG_NIL = 0,
	HXG_BOOL = 1,
	HXG_INT = 2,
	HXG_FLOAT = 3,
	HXG_STRING = 4,
	HXG_STRING_NAME = 5,
	HXG_NODE_PATH = 6,
	HXG_VECTOR2 = 7,
	HXG_VECTOR2I = 8,
	HXG_RECT2 = 9,
	HXG_RECT2I = 10,
	HXG_VECTOR3 = 11,
	HXG_VECTOR3I = 12,
	HXG_TRANSFORM2D = 13,
	HXG_VECTOR4 = 14,
	HXG_VECTOR4I = 15,
	HXG_PLANE = 16,
	HXG_QUATERNION = 17,
	HXG_AABB = 18,
	HXG_BASIS = 19,
	HXG_TRANSFORM3D = 20,
	HXG_PROJECTION = 21,
	HXG_COLOR = 22,
	HXG_RID = 23,
	HXG_OBJECT = 24,
	HXG_CALLABLE = 25,
	HXG_SIGNAL = 26,
	HXG_ARRAY = 27,
	HXG_DICTIONARY = 28,
	HXG_PACKED_BYTE_ARRAY = 29,
	HXG_PACKED_INT32_ARRAY = 30,
	HXG_PACKED_INT64_ARRAY = 31,
	HXG_PACKED_FLOAT32_ARRAY = 32,
	HXG_PACKED_FLOAT64_ARRAY = 33,
	HXG_PACKED_STRING_ARRAY = 34,
	HXG_PACKED_VECTOR2_ARRAY = 35,
	HXG_PACKED_VECTOR3_ARRAY = 36,
	HXG_PACKED_COLOR_ARRAY = 37,
	HXG_PACKED_VECTOR4_ARRAY = 38,
	HXG_CALLABLE_HANDLE = 39,
	HXG_CLOSURE = 40,
	HXG_OBJECT_PINNED = 41,
	HXG_TYPE_MAX = 42,
};

typedef struct HxValue {
	int32_t type;
	int32_t owned;
	int64_t i;
	double f[4];
	const char *s;
	const uint8_t *blob;
	int64_t blob_size;
} HxValue;

typedef struct HxHostApi {
	int32_t version;

	void (*log)(int p_level, const char *p_message);

	int (*call)(int64_t p_object, const char *p_method, const HxValue *p_args, int p_argc, HxValue *r_ret);

	int (*get_property)(int64_t p_object, const char *p_name, HxValue *r_ret);
	int (*set_property)(int64_t p_object, const char *p_name, const HxValue *p_value);

	int (*has_method)(int64_t p_object, const char *p_method);
	int (*is_instance_valid)(int64_t p_object);

	int (*get_class_name)(int64_t p_object, char *r_out, int p_out_size);

	void (*ref_object)(int64_t p_object);
	void (*unref_object)(int64_t p_object);

	int (*call_callable)(int64_t p_handle, const HxValue *p_args, int p_argc, HxValue *r_ret);
	void (*free_callable)(int64_t p_handle);

	int (*call_static)(const char *p_class, const char *p_method, const HxValue *p_args, int p_argc, HxValue *r_ret);

	int (*get_singleton)(const char *p_name, int64_t *r_object);

	int (*utility)(const char *p_op, int64_t p_object, const char *p_text, HxValue *r_ret);

	int (*variant_call)(const HxValue *p_target, const char *p_method, const HxValue *p_args, int p_argc, HxValue *r_ret);
	int (*variant_call_static)(const char *p_type, const char *p_method, const HxValue *p_args, int p_argc, HxValue *r_ret);

	int (*variant_get_member)(const HxValue *p_target, const char *p_name, HxValue *r_ret);
	int (*variant_set_member)(const HxValue *p_target, const char *p_name, const HxValue *p_value, HxValue *r_updated);

	int (*create_object)(const char *p_class, int64_t *r_object);

	int (*is_ref_counted)(int64_t p_object);
	int (*has_property)(int64_t p_object, const char *p_name);

	int (*value_equal)(const HxValue *p_a, const HxValue *p_b, int *r_equal);
	int (*value_compare)(const HxValue *p_a, const HxValue *p_b, int *r_compare);

	int (*variant_call_mutating)(const HxValue *p_target, const char *p_method, const HxValue *p_args, int p_argc, HxValue *r_ret, HxValue *r_updated);

	int (*update_texture)(int64_t p_texture, const void *p_pixels, int64_t p_size, int p_width, int p_height, int p_format);

	int (*push_audio_frames)(int64_t p_playback, const void *p_samples, int p_frames, int p_channels);

	int64_t (*file_open)(const char *p_path, int64_t *r_size);
	int64_t (*file_size)(int64_t p_handle);
	int64_t (*file_read)(int64_t p_handle, void *p_out, int64_t p_size);
	int64_t (*file_seek)(int64_t p_handle, int64_t p_position);
	void (*file_close)(int64_t p_handle);

	int64_t (*audio_stream_open)(double p_mix_rate, double p_buffer_len, double p_target_len);
	int (*audio_stream_attach)(int64_t p_handle, int64_t p_player);
	int (*audio_stream_write)(int64_t p_handle, const void *p_samples, int p_frames, int p_channels);
	int64_t (*audio_stream_buffered)(int64_t p_handle);
	void (*audio_stream_reset)(int64_t p_handle);
	int64_t (*audio_stream_stat)(int64_t p_handle, int p_which);
	void (*audio_stream_close)(int64_t p_handle);

} HxHostApi;

HXGODOT_EXPORT int hxgodot_install(const HxHostApi *p_api);

HXGODOT_EXPORT int hxgodot_start(void);

HXGODOT_EXPORT const char *hxgodot_last_error(void);

HXGODOT_EXPORT const char *hxgodot_last_stack_trace(void);

HXGODOT_EXPORT const char *hxgodot_library_info(void);

HXGODOT_EXPORT int hxgodot_has_class(const char *p_class_name);

HXGODOT_EXPORT int hxgodot_create(int64_t p_object_id, const char *p_class_name);

HXGODOT_EXPORT int hxgodot_has_method(int64_t p_object_id, const char *p_method);

HXGODOT_EXPORT int hxgodot_invoke(int64_t p_object_id, const char *p_method, const HxValue *p_args, int p_argc, HxValue *r_ret);

HXGODOT_EXPORT int hxgodot_get_field(int64_t p_object_id, const char *p_name, HxValue *r_ret);
HXGODOT_EXPORT int hxgodot_set_field(int64_t p_object_id, const char *p_name, const HxValue *p_value);

HXGODOT_EXPORT int hxgodot_get_members(int64_t p_object_id, char *r_out, int p_out_size);

HXGODOT_EXPORT void hxgodot_destroy(int64_t p_object_id);

HXGODOT_EXPORT void hxgodot_release_return(void);

HXGODOT_EXPORT int hxgodot_invoke_closure(int64_t p_closure, const HxValue *p_args, int p_argc, HxValue *r_ret);

HXGODOT_EXPORT void hxgodot_retain_closure(int64_t p_closure);
HXGODOT_EXPORT void hxgodot_release_closure(int64_t p_closure);

#ifdef __cplusplus
}
#endif
