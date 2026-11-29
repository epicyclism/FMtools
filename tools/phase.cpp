//
// Copyright (c) 2026 Paul Ranson, paul@epicyclism.com
//
//

#include <iostream>
#include <string>
#include <string_view>
#include <cmath>
#include <algorithm>
#include <numeric>
#include <ranges>
#include <charconv>

#include <fmt/format.h>
#include <fmt/ostream.h>

#include <boost/asio.hpp>

#include "constants.h"
#include "audio_file_reader.h"
#include "zero_crossing.h"

constexpr uint32_t clp2(uint32_t v)
{
	if (v == 0)
		return 1;
	v--;
	v |= v >> 1;
	v |= v >> 2;
	v |= v >> 4;
	v |= v >> 8;
	v |= v >> 16;
	v++;
	return v;
}

template <typename T> void from_chars(char const* arg, T& result)
{
	auto [ptr, ec] = std::from_chars(arg, arg + strlen(arg), result);
}

// assumes range from centre is valid....
template<size_t N, typename T> auto max_in_range(T const* centre)
{
	auto begin = centre - N;
	auto end = centre + N;
	return *std::max_element(begin, end, [](auto& l, auto& r) { return l.real() < r.real(); });
}

struct radial_params
{
	double inner = 0.0;
	double outer = 1.0;
	double duration = 1.0;
};

radial_params parse_radial_params(char const* arg)
{
	radial_params rp;
	std::string_view sv(arg);
	auto first = sv.find(',');
	if (first == std::string_view::npos)
		return rp;
	auto second = sv.find(',', first + 1);
	if (second == std::string_view::npos)
		return rp;
	from_chars(sv.data(), rp.inner);
	from_chars(sv.data() + first + 1, rp.outer);
	from_chars(sv.data() + second + 1, rp.duration);
	return rp;
}

double time_to_radius(double tm, radial_params const& rp)
{
	if(rp.inner == 0.0 && rp.outer == 1.0 && rp.duration == 1.0)
		return tm;
//	return rp.inner + (rp.outer - rp.inner) * (tm / rp.duration);
	return rp.outer - (rp.outer - rp.inner) * (tm / rp.duration);
}

void usage()
{
	fmt::println(std::cerr, "Usage: phase [-Dinner,outer,duration] <inputfile> [sample_rate]");
	fmt::println(std::cerr, "       inputfile should be a stereo audio recording of a tone.");
	fmt::println(std::cerr, "       ideally wav or flac. A 'raw' file coupled with a sample rate may also be used.");
	fmt::println(std::cerr, "       inner,outer,duration are optional parameters for converting the output to a radius,");
	fmt::println(std::cerr, "       where inner and outer define the radial limits and duration defines the time window.");
	fmt::println(std::cerr, "       Consider a test recording where we want interchannel phase at distance, rather than time");
	fmt::println(std::cerr, "       eg, ./phase -D57.5,145.0,965.0 ./data/sperling_45.wav > sperling_45_phase.dat");
	fmt::println(std::cerr, "        or ./phase -L -D57.5,145.0,1337.0 ./data/sperling_33.wav > sperling_33_phase.dat");
}

constexpr size_t FFT_SZ = 32768;

int main(int ac, char** av)
{
	int32_t sample_rate = -1;
	radial_params rp;

	if (ac < 2)
	{
		usage();
		return -1;
	}
	int arg = 1;
	while (arg < ac && av[arg][0] == '-')
	{
		switch(av[arg][1])
		{
		case 'D':
		case 'd':
			rp = parse_radial_params(av[arg] + 2); // skip "-D"
			break;
		default:
			fmt::println(std::cerr, "Unknown option: {}", av[1]);
			usage();
			return -1;
		}
		++arg;
	}
	if (arg == ac)
	{
		fmt::println(std::cerr, "Missing input file");
		usage();
		return -1;
	}
	if (ac > arg + 1)
		from_chars(av[arg + 1], sample_rate);
	signal_wrap<F> sw(av[arg], AUDIO_FILE_STEREO);
	auto buf_l = sw.get_l();
	auto buf_r = sw.get_r();
	if (buf_l.empty() || buf_r.empty())
	{
		fmt::println(std::cerr, "Couldn't open <{}>", av[arg]);
		return -1;
	}
	if (sample_rate == -1)
		sample_rate = sw.sample_rate_;
	if (sample_rate == -1)
		sample_rate = 96000; // default for raw file with nothing provided
	fmt::println("# Input file: {}", av[arg]);
	fmt::println("# Audio length: {}", buf_l.size());
	fmt::println("# Sample rate: {}", sample_rate);
	if (rp.inner != 0.0 || rp.outer != 1.0 || rp.duration != 1.0)
		fmt::println("# Radial parameters: inner = {}, outer = {}, duration = {}", rp.inner, rp.outer, rp.duration);
	fmt::println("# plot phase difference between channels with gnuplot : plot 'phase.dat' with lines smooth acsplines");

	boost::asio::thread_pool pool(2);
	std::vector<F> phase1;
	std::vector<F> phase2;
	double avl = 0.0;
	double avr = 0.0;
	boost::asio::post(pool, [&]() {
		phase1 = collect_zero_crossings(buf_l);
		avl = average_zero_crossing_interval(phase1);
	});
	boost::asio::post(pool, [&]() {	
		phase2 = collect_zero_crossings(buf_r);
		avr = average_zero_crossing_interval(phase1);
	});
	pool.join();

	double tm = 0.0;
	samples_to_angle sta(zero_crossing_frequency(avl, sample_rate), sample_rate);
	auto il = phase1.begin();
	auto ir = phase2.begin();
	for(; il != phase1.end(); ++il, ++ir)
	{
		tm += *il / sample_rate;
		fmt::println("{} {:.6f}", time_to_radius(tm, rp), sta(*il - *ir));
	}
	//fmt::println("{} {:.6f}", time_to_radius(tm, rp), mod_pi(phase1.imag() - phase2.imag()));
	fmt::println("# Processed {} seconds of audio", tm);
}