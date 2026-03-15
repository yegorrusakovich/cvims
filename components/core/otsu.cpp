#include "otsu.hpp"
#include <algorithm>
#include <esp_log.h>
#include <vector>
#include <unordered_map>

namespace {
using Hist = std::unordered_map<std::uint8_t, std::uint32_t>;

Hist GetHist(Frame const & frame)
{
  Hist hist;
  for (auto pixel : frame.data)
    hist[pixel]++;
  return hist;
}

float VarianceAt(std::vector<float> const & probabilities, float total_mean, std::vector<float> val, std::size_t index)
{
    auto const p = probabilities[index];
    if (p == 0 || p == 1.0f) return -1.0f;

    auto const np = 1.0f - p;

    auto const first_mean = val[index] / p;
    auto const second_mean = (total_mean - p * first_mean) / np;
    auto const dif = second_mean - first_mean;
    return p * np * dif * dif;
}

}

std::uint8_t BisectionOtsuThreshold(Frame const & frame)
{
  auto hist = GetHist(frame);

  auto const thresholds_count = hist.size();
  std::vector<std::uint8_t> thresholds;
  thresholds.reserve(thresholds_count);
  std::vector<float> probs;
  probs.reserve(thresholds_count);

  auto const count = static_cast<float>(frame.data.size());

  for (auto const [pix, freq] : hist) {
    thresholds.emplace_back(pix);
    probs.emplace_back(freq / count);
  }

  auto prob_cum = std::vector(thresholds_count, 0.0f);
  auto sum_cum = std::vector(thresholds_count, 0.0f);

  auto prob_acc = 0.0f;
  auto sum_acc = 0.0f;

  for (auto i = 0; i < thresholds_count; i++) {
    prob_acc += probs[i];
    sum_acc += thresholds[i] * probs[i];

    prob_cum[i] = prob_acc;
    sum_cum[i] = sum_acc;
  }

  auto const total_mean = sum_cum.back();


  auto left = 0;
  auto right = thresholds_count - 1;

  while (right - left > 3)
  {
    auto const mid = (left + right) / 2;
    auto const var_left = VarianceAt(prob_cum, total_mean, sum_cum, left);
    auto const var_mid= VarianceAt(prob_cum, total_mean, sum_cum, mid);
    auto const var_right = VarianceAt(prob_cum, total_mean, sum_cum, right);
 
    if (var_mid < var_left){
      right = mid;
    } else if (var_mid < var_right) {
      left = mid;
    }
    else {
      right = mid;
      left = mid;
    }
  }

  auto best_index = left;
  auto best_var = VarianceAt(prob_cum, total_mean, sum_cum, best_index);
  for (auto i = left + 1; i <= right; i++) {
    if (auto const var = VarianceAt(prob_cum, total_mean, sum_cum, i); var > best_var) {
      best_var = var;
      best_index = i;
    }
  }
  return thresholds[best_index];
}

std::uint8_t ClassicOtsuThreshold(Frame const & frame)
{
  auto hist = GetHist(frame);

  auto const thresholds_count = hist.size();
  std::vector<std::uint8_t> thresholds;
  thresholds.reserve(thresholds_count);
  std::vector<float> probs;
  probs.reserve(thresholds_count);

  auto const count = static_cast<float>(frame.data.size());

  for (auto const [pix, freq] : hist) {
    thresholds.emplace_back(pix);
    probs.emplace_back(freq / count);
  }

  auto prob_cum = std::vector(thresholds_count, 0.0f);
  auto sum_cum = std::vector(thresholds_count, 0.0f);

  auto prob_acc = 0.0f;
  auto sum_acc = 0.0f;

  for (auto i = 0; i < thresholds_count; i++) {
    prob_acc += probs[i];
    sum_acc += thresholds[i] * probs[i];

    prob_cum[i] = prob_acc;
    sum_cum[i] = sum_acc;
  }

  auto const total_mean = sum_cum.back();

  auto best_index = 0;
  auto best_var = -1.0f;
  for (auto i = 0; i < thresholds_count; i++){
    if (auto const var = VarianceAt(prob_cum, total_mean, sum_cum, i); var > best_var) {
      best_var = var;
      best_index = i;
    }
  }
  return thresholds[best_index];
}
