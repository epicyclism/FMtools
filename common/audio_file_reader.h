//
// Copyright (c) 2026 Paul Ranson, paul@epicyclism.com
//
//
#pragma once

#include <vector>
#include <string_view>
#include <tuple>
#include "mm_file.h"

// flags, 0 = mono, 1 = left, 2 = right, 3 = stereo
// returns pair of vector of samples and sample rate
// on error, vector is empty and sample rate contains error code.
//
std::pair<std::vector<float>, uint32_t> read_audio_file(const char* filename, uint32_t flags);
std::pair<std::vector<float>, uint32_t> read_raw_file(const char* filename, uint32_t flags);

// special case for when we want both channels of a stereo file.
std::tuple<std::vector<float>, std::vector<float>, uint32_t> read_audio_file_stereo(const char* filename);
std::tuple<std::vector<float>, std::vector<float>, uint32_t> read_raw_file_stereo(const char* filename);

#include <string_view>

// define flags for consistency...
//
constexpr uint32_t AUDIO_FILE_MONO = 0;
constexpr uint32_t AUDIO_FILE_LEFT = 1;
constexpr uint32_t AUDIO_FILE_RIGHT = 2;
constexpr uint32_t AUDIO_FILE_STEREO = 3;

constexpr std::string_view descflags[] = { "mono", "left", "right", "stereo" };

// if an audio file, read it, if a raw data file, map it.
// return ptr/size pair
//
template<typename fp_t>
struct signal_wrap
{
	std::vector<fp_t> data_;
	std::vector<fp_t> data2_;

	int32_t sample_rate_ = -1;

	signal_wrap(const char* fn, int flags)
	{
		std::string_view  fns(fn);
		if (fns.ends_with(".wav") || fns.ends_with(".WAV") || fns.ends_with(".flac") || fns.ends_with(".FLAC"))
		{
			if(flags == AUDIO_FILE_STEREO)
			{
				auto [data1, data2, sample_rate] = read_audio_file_stereo(fn);
				data_ = std::move(data1);
				data2_ = std::move(data2);
				sample_rate_ = sample_rate;
			}
			else
			{
				auto [data, sample_rate] = read_audio_file(fn, flags);
				data_ = std::move(data);
				sample_rate_ = sample_rate;
			}
		}
		else // assume it's a raw file
		{
			if(flags == AUDIO_FILE_STEREO)
			{
				auto [data1, data2, sample_rate] = read_raw_file_stereo(fn);
				data_ = std::move(data1);
				data2_ = std::move(data2);
				sample_rate_ = sample_rate;
			}
			else
			{
				auto [data, sample_rate] = read_raw_file(fn, flags);
				data_ = std::move(data);
				sample_rate_ = sample_rate;
			}
		}
	}
	std::pair<fp_t const*, size_t> get() const
	{
		return { data_.data(), data_.size() };
	}
	std::pair<fp_t const*, size_t> get2() const
	{
		return { data2_.data(), data2_.size() };
	}

	auto get_l() const
	{
		return data_;
	}
	auto get_r() const
	{
		return data2_;
	}
};
