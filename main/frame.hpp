#ifndef CVIMS_FRAME_H_
#define CVIMS_FRAME_H_

#include <cstdint>

struct Frame {
  std::uint8_t* buff;
  std::size_t len;
  std::size_t width;
  std::size_t height;
};

#endif
