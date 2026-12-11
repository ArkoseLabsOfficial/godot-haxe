/**************************************************************************/
/*  haxe_audio_stream.h                                                   */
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

#include "core/object/object.h"
#include "core/templates/safe_refcount.h"
#include "core/templates/vector.h"
#include "servers/audio/audio_stream.h"

class HaxeAudioStream : public AudioStream {
	GDSOFTCLASS(HaxeAudioStream, AudioStream);
	friend class HaxeAudioStreamPlayback;

	float mix_rate = 44100.0f;

	float buffer_len = 1.5f;

	int target_frames = 0;

	int high_water_frames = 0;

	Vector<AudioFrame> ring;
	uint32_t ring_mask = 0;

	SafeNumeric<uint64_t> write_frame;
	SafeNumeric<uint64_t> read_frame;
	SafeNumeric<uint64_t> dropped_frames;
	SafeNumeric<uint64_t> underrun_count;
	SafeNumeric<uint64_t> trimmed_frames;
	SafeNumeric<uint32_t> warming;

	void _resize_ring();

public:
	HaxeAudioStream();
	~HaxeAudioStream();

	void configure(double p_mix_rate, double p_buffer_len, double p_target_len);

	double get_mix_rate() const { return mix_rate; }

	int write_frames(const int16_t *p_samples, int p_frames, int p_channels);

	int64_t buffered_frames() const;

	int pull_frames(AudioFrame *p_buffer, int p_frames);

	void reset_queue();

	uint64_t get_dropped_frames() const { return dropped_frames.get(); }
	uint64_t get_underrun_count() const { return underrun_count.get(); }
	uint64_t get_trimmed_frames() const { return trimmed_frames.get(); }

	virtual Ref<AudioStreamPlayback> instantiate_playback() override;
	virtual String get_stream_name() const override;

	virtual double get_length() const override;
	virtual bool is_monophonic() const override;
};

class HaxeAudioStreamPlayback : public AudioStreamPlaybackResampled {
	GDSOFTCLASS(HaxeAudioStreamPlayback, AudioStreamPlaybackResampled);
	friend class HaxeAudioStream;

	Ref<HaxeAudioStream> stream;
	bool active = false;

protected:
	virtual int _mix_internal(AudioFrame *p_buffer, int p_frames) override;
	virtual float get_stream_sampling_rate() override;

public:
	HaxeAudioStreamPlayback();

	virtual void start(double p_from_pos = 0.0) override;
	virtual void stop() override;
	virtual bool is_playing() const override;

	virtual int get_loop_count() const override;
	virtual double get_playback_position() const override;
	virtual void seek(double p_time) override;
};
