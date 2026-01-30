#include "camera.hpp"

#include <esp_camera.h>
#include <esp_err.h>

#include "sensor.h"

#define BOARD_ESP32CAM_AITHINKER
#include "pinout.hpp"

bool Camera::Init() {
  config_ = {
      .pin_pwdn = CAM_PIN_PWDN,
      .pin_reset = CAM_PIN_RESET,
      .pin_xclk = CAM_PIN_XCLK,
      .pin_sccb_sda = CAM_PIN_SIOD,
      .pin_sccb_scl = CAM_PIN_SIOC,

      .pin_d7 = CAM_PIN_D7,
      .pin_d6 = CAM_PIN_D6,
      .pin_d5 = CAM_PIN_D5,
      .pin_d4 = CAM_PIN_D4,
      .pin_d3 = CAM_PIN_D3,
      .pin_d2 = CAM_PIN_D2,
      .pin_d1 = CAM_PIN_D1,
      .pin_d0 = CAM_PIN_D0,
      .pin_vsync = CAM_PIN_VSYNC,
      .pin_href = CAM_PIN_HREF,
      .pin_pclk = CAM_PIN_PCLK,

      // XCLK 20MHz or 10MHz for OV2640 double FPS (Experimental)
      .xclk_freq_hz = 20000000,
      .ledc_timer = LEDC_TIMER_0,
      .ledc_channel = LEDC_CHANNEL_0,

      .pixel_format = PIXFORMAT_GRAYSCALE,
      .frame_size = FRAMESIZE_QVGA,
      .jpeg_quality = 12,  // not used
      .fb_count = 1,
      .fb_location = CAMERA_FB_IN_DRAM,
      .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
      .sccb_i2c_port = {}  // not used
  };

  return ESP_OK == esp_camera_init(&config_);
}

Camera::~Camera() { esp_camera_deinit(); }

void Camera::RetriveFrame() {
  if (HaveFrame()) FreeFrame();
  curr_frame_ = esp_camera_fb_get();
}

void Camera::FreeFrame() {
  esp_camera_fb_return(const_cast<camera_fb_t*>(curr_frame_));
}

bool Camera::HaveFrame() const { return curr_frame_ != nullptr; }

namespace {
Frame ToFrame(camera_fb_t const & fb) {
  return {
      .buff = fb.buf, .len = fb.len, .width = fb.width, .height = fb.height};
}
}  // namespace

Frame Camera::GetFrame() const { return ToFrame(*curr_frame_); }
