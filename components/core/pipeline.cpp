#include "pipeline.hpp"

#include <esp_log.h>
#include <algorithm>
#include <cassert>
#include <cmath>


namespace
{
constexpr auto kLogTag = "MotionDetector";
}

void Pipeline::Execute(Frame & frame)
{
  for (auto & stage : stages_)
    stage(frame);
}

void PipelineBuilder::SetBackgroundSubtraction(ProcStage stage)
{
  bg_subtraction_ = std::move(stage);
}

void PipelineBuilder::SetThresholding(ProcStage stage)
{
  thresholding_ = std::move(stage);
}

Pipeline PipelineBuilder::Build()
{
  Pipeline res;
  res.stages_.reserve(2);
  res.stages_.emplace_back(std::move(bg_subtraction_));
  res.stages_.emplace_back(std::move(thresholding_));
  return res;
}

bool Detector::IsMotion(Frame const & frame)
{
  constexpr auto kFilledFramePercentForMotionDetected= 0.2;
  auto const count_needed = static_cast<std::size_t>(frame.height * frame.width * kFilledFramePercentForMotionDetected);
  std::size_t filled_count = 0;
  for (auto const & pix : frame.data)
  {
    if (pix > 0)
      filled_count += 1;
  }
  return filled_count > count_needed;
}

BackgroundSubtraction::BackgroundSubtraction(Frame const & frame)
{
  background_model_storage_.reserve(frame.data.size());
  std::ranges::copy(frame.data.cbegin(), frame.data.cend(),
                    std::back_inserter(background_model_storage_));

  background_model_ = frame;
  background_model_.data = background_model_storage_;
}

bool BackgroundSubtraction::BuildBackground(Frame const & frame)
{
  constexpr auto kModelGrowCoefficient = 0.1;
  constexpr auto kSufficentDiff = 0.05;
  constexpr auto kMinBuiltFrames = 5;

  auto const frame_size = frame.data.size();

  assert(frame_size == background_model_.data.size());

  std::int64_t bg_cum = 0;
  std::int64_t frame_cum = 0;
  for (auto i = 0; i < frame_size; i++) {
    auto & bg_pix = background_model_.data[i];
    auto const frame_pix = frame.data[i];
    bg_cum += bg_pix;
    frame_cum += frame_pix;

    auto const pix =
        std::lround((1. - kModelGrowCoefficient) * background_model_.data[i] +
                    kModelGrowCoefficient * (frame.data[i]));
    bg_pix = static_cast<std::uint8_t>(std::clamp(pix, 0l, 255l));
  }

  built_frames_ += 1;
  auto const diff = std::abs(frame_cum - bg_cum);
  auto const max_diff = kSufficentDiff * bg_cum;
  return built_frames_ < kMinBuiltFrames || diff > max_diff;
}

void BackgroundSubtraction::Subtract(Frame & frame)
{
  assert(frame.data.size() == background_model_.data.size());
  for (auto i = 0; auto & pix : frame.data)
  {
    auto const diff = pix - background_model_.data[i++];
    pix = static_cast<std::uint8_t>(std::clamp(diff, 0, 255));
  }
}
