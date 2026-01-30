#include "fs.hpp"

#include <driver/sdmmc_host.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>

#include <algorithm>
#include <array>
#include <cstdio>

#include "driver/sdmmc_default_configs.h"
#include "esp_err.h"
#include "sd_protocol_types.h"

static constexpr std::string_view kMountPoint = "/s";

// TODO RYS no except by default? will it change assembly? check
bool InitFs() {
  sdmmc_card_t* card;
  auto const mount_config = esp_vfs_fat_sdmmc_mount_config_t{
      .format_if_mount_failed = false, .max_files = 1};

  sdmmc_host_t const host = SDMMC_HOST_DEFAULT();
  sdmmc_slot_config_t const slot_config = SDMMC_SLOT_CONFIG_DEFAULT();
  auto res = esp_vfs_fat_sdmmc_mount(kMountPoint.data(), &host, &slot_config,
                                     &mount_config, &card);
  // TODO RYS error processing
  return res == ESP_OK;
}

bool WritePgm(std::string_view filename, Frame frame) {
  constexpr auto max_filename_lentgh = 16;
  std::array<char, max_filename_lentgh> filename_buffer = {};
  sprintf(filename_buffer.data(), "%s/%s", kMountPoint.data(), filename.data());
  auto* file_descriptor = fopen(filename_buffer.data(), "w");
  if (file_descriptor == nullptr) return false;
  fprintf(file_descriptor, "P5\n%zu %zu\n255\n", frame.width, frame.height);
  fwrite(frame.buff, 1, frame.len, file_descriptor);
  fclose(file_descriptor);
  return true;
}
