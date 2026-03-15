#ifndef CVIMS_OTSU_HPP
#define CVIMS_OTSU_HPP

#include "frame.hpp"

std::uint8_t BisectionOtsuThreshold(Frame const & frame);
std::uint8_t ClassicOtsuThreshold(Frame const & frame);

#endif  // CVIMS_OTSU_HPP
