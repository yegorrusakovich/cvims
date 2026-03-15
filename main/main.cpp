#include <esp_log.h>
#include <freertos/FreeRTOS.h>

#include <cassert>
#include <functional>

#include "camera.hpp"

#include "otsu.hpp"
#include "pipeline.hpp"

constexpr auto kLogTag = "main";

void HeatCam(Camera & cam)
{
  for (auto i = 0; i < 3; i++) {
    FrameGuard const fg = cam;
    assert(fg.Have() && "No frame acquired for cam probe");
  }
}

BackgroundSubtraction InitBackground(Camera & cam)
{
  cam.RetriveFrame();
  assert(cam.HaveFrame() && "No frame acquired for background model allocation");
  auto bg_sub = BackgroundSubtraction{cam.GetFrame()};
  auto isBuilt = false;
  do {
    FrameGuard const guard = cam;
    assert(guard.Have() && "No frame acquired for bg model");
    isBuilt = bg_sub.BuildBackground(guard.Get());
  } while (!isBuilt);
  return bg_sub;
}

void PrintHeapInfo(const char* tag)
{
    size_t free_dram = heap_caps_get_free_size(MALLOC_CAP_8BIT);
    size_t min_free_dram = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    size_t free_all = esp_get_free_heap_size();
    size_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    ESP_LOGI("MEMORY", "[%s] Free DRAM: %zu, Min DRAM: %zu, Total free: %zu, Internal: %zu", 
             tag, free_dram, min_free_dram, free_all, free_internal);
}

Pipeline BuildPipeline(BackgroundSubtraction && bg_sub)
{
  PipelineBuilder builder;
  PrintHeapInfo("Before move sub");
  builder.SetBackgroundSubtraction(std::bind_front(&BackgroundSubtraction::Subtract, std::move(bg_sub)));
  PrintHeapInfo("After move sub");
  builder.SetThresholding([](Frame & f) {
      auto const th = ClassicOtsuThreshold(f);
      for (auto & p : f.data) if (p >= th) p = 0;
  });
  PrintHeapInfo("Before return pipeline");
  return builder.Build();
}

bool InitAll(Camera & cam)
{
  if (!cam.Init()) {
    ESP_LOGE(kLogTag, "Can't init cam");
    return false;
  }
  return true;
}

#include "esp_heap_caps.h"
#include "esp_log.h"

extern "C" void app_main() {
  Camera cam;
  if (!InitAll(cam))
    return;

  HeatCam(cam);
  PrintHeapInfo("Before bg init");
  auto bg_sub = InitBackground(cam);
  PrintHeapInfo("After bg init");
  ESP_LOGI(kLogTag, "Bg model built");
  auto pipeline = BuildPipeline(std::move(bg_sub));
  PrintHeapInfo("After built pipeline");
  Detector detect;
  for (;;) {
    FrameGuard const fg{cam};
    assert(fg.Have() && "Frame not accuired");
    auto frame = fg.Get();
    pipeline.Execute(frame);
    if (detect.IsMotion(frame))
      ESP_LOGI(kLogTag, "M");
    else
      ESP_LOGI(kLogTag, "N");
  }
}
