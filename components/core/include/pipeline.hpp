#ifndef CVIMS_PIPELINE_HPP
#define CVIMS_PIPELINE_HPP

#include <cstdint>
#include <functional>
#include <vector>

#include "frame.hpp"

using ProcStage = std::move_only_function<void(Frame &)>;

class PipelineBuilder;

class Pipeline final
{
  friend class PipelineBuilder;
public:
  void Execute(Frame & frame);
private:
  std::vector<ProcStage> stages_;
};

class PipelineBuilder final
{
public:
  void SetBackgroundSubtraction(ProcStage stage);
  void SetThresholding(ProcStage stage);

  Pipeline Build();
private:
  ProcStage bg_subtraction_;
  ProcStage thresholding_;
};

class Detector final
{
public:
  /// Take frame after all processing stage
  /// and return whether motion happened
  bool IsMotion(Frame const & frame);
};

class BackgroundSubtraction final
{
public:
  explicit BackgroundSubtraction(Frame const & frame);

  BackgroundSubtraction(BackgroundSubtraction const &) = delete;
  BackgroundSubtraction & operator=(BackgroundSubtraction const &) = delete;

  BackgroundSubtraction(BackgroundSubtraction &&) = default;
  BackgroundSubtraction & operator=(BackgroundSubtraction &&) = default;

  /// @return true if difference in background and incoming frame
  /// still big enough and more BuildBackground calls needed
  bool BuildBackground(Frame const & frame);

  void Subtract(Frame & frame);

  Frame GetBgModel() const { return background_model_; }
private:
  std::vector<std::uint8_t> background_model_storage_;
  Frame background_model_;
  std::size_t built_frames_ = 0;
};

#endif
