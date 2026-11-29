//
// Copyright (c) 2008-2026 Paul Ranson, paul@epicyclism.com
//
// Refer to licence in repository.
//
#pragma once

#include <numbers>

using F = float;

constexpr F TWO = 2.0;
constexpr F TWO_PI  = std::numbers::pi * 2.0 ;
constexpr F PI_FOUR = std::numbers::pi / 4.0;

constexpr F thirty_three = 100.0 / 3.0;

template<typename T>
T mod_pi(T phase)
{
    while (phase > std::numbers::pi)
        phase -= TWO_PI;
    while (phase < -std::numbers::pi)
        phase += TWO_PI;
    return phase;
}