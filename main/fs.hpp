#ifndef CVIMS_FS_H_
#define CVIMS_FS_H_

#include <string_view>

#include "frame.hpp"

bool InitFs();

/// Write portable graymap to file
/// @param filename 8.3 filename format
/// @attention when write to sdcard, flash LED for esp32 on the same pin
/// and flash light appears
bool WritePgm(std::string_view filename, Frame frame);

#endif
