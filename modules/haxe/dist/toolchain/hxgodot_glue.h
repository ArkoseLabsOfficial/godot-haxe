/**************************************************************************/
/*  hxgodot_glue.h                                                        */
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

#ifndef HXCPP_H
#error "include <hxcpp.h> before hxgodot_glue.h"
#endif

#include "hxgodot_abi.h"

Dynamic hxgodot_haxe_call(String p_object_id, String p_method, Array<Dynamic> p_args);
Dynamic hxgodot_haxe_call_static(String p_class, String p_method, Array<Dynamic> p_args);
Dynamic hxgodot_haxe_get_property(String p_object_id, String p_name);
void hxgodot_haxe_set_property(String p_object_id, String p_name, Dynamic p_value);
bool hxgodot_haxe_has_method(String p_object_id, String p_method);
bool hxgodot_haxe_has_property(String p_object_id, String p_name);

Dynamic hxgodot_haxe_variant_call(Dynamic p_target, String p_method, Array<Dynamic> p_args);
Dynamic hxgodot_haxe_variant_call_static(String p_type, String p_method, Array<Dynamic> p_args);

Dynamic hxgodot_haxe_variant_call_mutating(Dynamic p_target, String p_method, Array<Dynamic> p_args);

Dynamic hxgodot_haxe_get_member(Dynamic p_target, String p_name);
void hxgodot_haxe_set_member(Dynamic p_target, String p_name, Dynamic p_value);

bool hxgodot_haxe_value_equal(Dynamic p_a, Dynamic p_b);
int hxgodot_haxe_value_compare(Dynamic p_a, Dynamic p_b);

Dynamic hxgodot_haxe_create_object(String p_class);
Dynamic hxgodot_haxe_singleton(String p_name);

String hxgodot_haxe_script_self_id(Dynamic p_wrapper);
String hxgodot_haxe_new_object(String p_class);
void hxgodot_haxe_bind_wrapper(Dynamic p_wrapper, String p_object_id);
bool hxgodot_haxe_in_script_creation();

Dynamic hxgodot_haxe_call_closure(int p_closure, Array<Dynamic> p_args);
bool hxgodot_haxe_is_valid(String p_object_id);
String hxgodot_haxe_class_name(String p_object_id);
bool hxgodot_haxe_is_ref_counted(String p_object_id);

bool hxgodot_haxe_update_texture(String p_texture_id, const void *p_pixels, int p_size, int p_width, int p_height, int p_format);
int hxgodot_haxe_push_audio_frames(String p_playback_id, const void *p_samples, int p_frames, int p_channels);

int hxgodot_haxe_file_open(String p_path);
int64_t hxgodot_haxe_file_size(int p_handle);
int hxgodot_haxe_file_read(int p_handle, const void *p_out, int p_size);
int hxgodot_haxe_file_seek(int p_handle, int64_t p_position);
void hxgodot_haxe_file_close(int p_handle);

int hxgodot_haxe_audio_stream_open(double p_mix_rate, double p_buffer_len, double p_target_len);
bool hxgodot_haxe_audio_stream_attach(int p_handle, String p_player_id);
int hxgodot_haxe_audio_stream_write(int p_handle, const void *p_samples, int p_frames, int p_channels);
int hxgodot_haxe_audio_stream_buffered(int p_handle);
void hxgodot_haxe_audio_stream_reset(int p_handle);
int hxgodot_haxe_audio_stream_stat(int p_handle, int p_which);
void hxgodot_haxe_audio_stream_close(int p_handle);

int hxgodot_haxe_store_closure(Dynamic p_function);
void hxgodot_haxe_attach_closure_finalizer(Dynamic p_wrapper, int p_closure);
void hxgodot_haxe_attach_handle_finalizer(Dynamic p_wrapper, int p_handle);

void hxgodot_haxe_log(int p_level, String p_message);
String hxgodot_haxe_engine_version();
String hxgodot_haxe_type_name(Dynamic p_value);
