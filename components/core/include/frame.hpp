#ifndef CVIMS_FRAME_H_
#define CVIMS_FRAME_H_
#include <cstdint>
#include <span>

struct Frame {
  std::span <std::uint8_t> data;
  std::size_t width;
  std::size_t height;
};

#endif
