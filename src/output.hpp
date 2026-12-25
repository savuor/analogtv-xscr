#pragma once

#include "precomp.hpp"
#include "utils.hpp"

namespace atv
{

struct Output
{
  Output() { }

 /**
 * @brief Currently supported are: ":highgui", ":qt", and video files
 * 
 * @param s Filename or output name
 * @param imgSize Image size to write
 * @param fps Frames per second for the output (makes sense for video files)
 * @return Output object
 */
  static std::shared_ptr<Output> create(const atv::ParametricString& s, cv::Size imgSize, double fps = 30.0);
  static std::shared_ptr<Output> create(const nlohmann::json& j, cv::Size imgSize, double fps = 30.0);

  using JsonFactory = std::function<std::shared_ptr<Output>(const nlohmann::json&, cv::Size)>;
  using ParametricFactory = std::function<std::shared_ptr<Output>(const ParametricString&, cv::Size)>;

  static void registerFactory(const std::string& type, JsonFactory jsonFactory, ParametricFactory paramFactory);

  virtual void send(const cv::Mat& m) = 0;

  virtual ~Output() { }
};

} // ::atv
