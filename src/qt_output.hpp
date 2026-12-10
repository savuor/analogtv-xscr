#pragma once

#include "output.hpp"

namespace atv
{

struct QtOutput : Output
{
  explicit QtOutput(cv::Size imgSize);

  void send(const cv::Mat& m) override;

  ~QtOutput() override;

private:
  struct Impl;
  std::unique_ptr<Impl> impl;
};

} // ::atv
