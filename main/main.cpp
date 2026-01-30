#include <esp_log.h>
#include <freertos/FreeRTOS.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string_view>
#include <vector>

#include "camera.hpp"
#include "fs.hpp"

constexpr auto kProcesserName = "Process";
constexpr auto kProcesserStackSize = 1024u;
constexpr auto kProcesserPriority = 1u;
constexpr auto kLogTag = "cvims";
constexpr auto kTicketsToNotification = pdMS_TO_TICKS(200);

// assert on byte is 8 bits
static_assert(sizeof(std::byte) == sizeof(std::uint8_t) && CHAR_BIT == 8);

namespace {
class MotionDetector {
 public:
  void BuildBackground(Frame frame);
  bool IsMotionDetected(Frame frame);

  void Allocate(Frame frame);

  Frame GetBgModel() const { return background_model_; }

 private:
  static constexpr auto kModelGrowCoefficient = 0.1;
  /// difference between pixels in such value means movement
  /// @note pixel in range [0;255] grayscale
  static constexpr auto kMovementTreshold = 40;
  static constexpr auto kFramePercent = 0.5;

  std::vector<std::uint8_t> background_model_storage_;
  Frame background_model_;

  std::uint32_t motion_detected_treshold_ = 0;
};

void WriteBackgroundModelToFile(Frame grayscale_frame);
void WriteCountedFrame(Frame grayscale_frame);
}  // namespace

extern "C" void app_main() {
  if (!InitFs()) {
    ESP_LOGE(kLogTag, "Filesystem init failed");
    return;
  }

  Camera cam;
  if (!cam.Init()) {
    ESP_LOGE(kLogTag, "Camera init failed");
    return;
  }

  // sometimes first frames have green parts
  for (auto i = 0; i < 3; i++) {
    FrameGuard const fg = cam;
    if (!fg.Have()) ESP_LOGE(kLogTag, "No frame acquired for camera probe");
  }

  MotionDetector detector;

  // Allocate buffer
  {
    FrameGuard const fg{cam};
    if (fg.Have())
      detector.Allocate(fg.Get());
    else
      ESP_LOGE(kLogTag, "No frame acquired for background model allocation");
  }

  for (auto i = 0; i < 10; i++) {
    FrameGuard const fg = cam;
    if (fg.Have())
      detector.BuildBackground(fg.Get());
    else
      ESP_LOGE(kLogTag, "No frame acquired for background model creation");
  }

  ESP_LOGI(kLogTag, "Background model built");

  WriteBackgroundModelToFile(detector.GetBgModel());

  for (;;) {
    FrameGuard const fg{cam};
    if (!fg.Have()) {
      ESP_LOGI(kLogTag, "Frame skip");
      continue;
    }

    auto const frame = fg.Get();

    if (detector.IsMotionDetected(frame)) {
      ESP_LOGI(kLogTag, "MOTION");
      WriteCountedFrame(frame);
    } else
      ESP_LOGI(kLogTag, "NONE");
  }
}

namespace {

void MotionDetector::BuildBackground(Frame frame) {
  if (frame.len != background_model_.len) {
    ESP_LOGE(kLogTag, "Model and frame have different sizes: %d %d", frame.len,
             background_model_.len);
    return;
  }

  for (auto i = 0; i < frame.len; i++) {
    auto const pix =
        std::lround((1 - kModelGrowCoefficient) * background_model_.buff[i] +
                    kModelGrowCoefficient * (frame.buff[i]));
    background_model_.buff[i] =
        static_cast<std::uint8_t>(std::clamp(pix, 0l, 255l));

    if (i % 10000 == 0) ESP_LOGI(kLogTag, "New bgmodel val: %d", pix);
  }
}

bool MotionDetector::IsMotionDetected(Frame frame) {
  std::uint32_t diff_sum = 0;
  for (auto i = 0; i < frame.len; i++) {
    auto const diff = std::abs(frame.buff[i] - background_model_.buff[i]);
    if (diff >= kMovementTreshold) diff_sum += diff;

    if (diff_sum >= motion_detected_treshold_) [[unlikely]]
      return true;
  }
  ESP_LOGI(kLogTag, "actual and needed: %d %d", diff_sum,
           motion_detected_treshold_);
  return false;
}

void MotionDetector::Allocate(Frame frame) {
  background_model_storage_.reserve(frame.len);
  std::ranges::copy(frame.buff, frame.buff + frame.len,
                    std::back_inserter(background_model_storage_));

  background_model_ = frame;
  background_model_.buff = background_model_storage_.data();

  motion_detected_treshold_ = static_cast<std::uint32_t>(
      (frame.width * frame.height) * kFramePercent * kMovementTreshold);
}

void WriteBackgroundModelToFile(Frame grayscale_frame) {
  if (!WritePgm("bg_m.pgm", grayscale_frame))
    ESP_LOGE(kLogTag, "Can't write background model");
}

void WriteCountedFrame(Frame grayscale_frame) {
  static auto frame_counter = 0;
  std::array<char, 16> filename_buffer;
  std::uint32_t const size =
      sprintf(filename_buffer.data(), "m%d.pgm", frame_counter++);
  WritePgm(std::string_view{filename_buffer.data(), size}, grayscale_frame);
}

}  // namespace
