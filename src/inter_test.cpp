#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

template<typename TV, typename TF>
void interpolateBox1d(const std::vector<TV>& values, const std::vector<TF>& lengths, size_t targetSize, std::vector<TV>& output)
{
  assert(values.size() == lengths.size());
  output.assign(targetSize, TV {});

  size_t out_i = 0;
  TF accumulated_length = 0;
  TV accumulated_value { };
  for (size_t sample_i = 0; sample_i < values.size() && out_i < targetSize; sample_i++)
  {
    TF sample_length = lengths[sample_i];
    TV value = values[sample_i];
    assert(sample_length >= 0);

    while (sample_length > 0 && out_i < targetSize)
    {
      TF value_length = 1 - accumulated_length;
      if (sample_length >= value_length)
      {
        accumulated_value += value * value_length;
        output[out_i] = accumulated_value;
        out_i++;

        sample_length -= value_length;

        accumulated_value = TV { };
        accumulated_length = 0;
      }
      else
      {
        accumulated_value += value * sample_length;
        accumulated_length += sample_length;
        sample_length = 0;
      }
    }
  }

  if (out_i < targetSize)
  {
    output[out_i] = accumulated_value;
  }
}


template<typename TV, typename TF>
void interpolateLinear1d(const std::vector<TV>& values, const std::vector<TF>& lengths,
                         size_t targetSize, std::vector<TV>& output)
{
  assert(values.size() == lengths.size());
  output.assign(targetSize, TV {});

  const size_t n = values.size();
  if (n == 0)
    return;

  std::vector<TF> centers(n);
  TF start = 0;
  for (size_t i = 0; i < n; i++)
  {
    assert(lengths[i] >= 0);
    centers[i] = start + lengths[i] / 2;
    start += lengths[i];
  }
  const TF total = start;

  const TV zero {};

  // Segments k = 0..n:
  //   k == 0 : [0, c0]          ramp 0 -> v0
  //   0<k<n  : [c(k-1), c(k)]   linear v(k-1) -> v(k)
  //   k == n : [c(n-1), total]  ramp v(n-1) -> 0
  size_t k = 0;
  for (size_t j = 0; j < targetSize && k <= n; j++)
  {
    const TF a = static_cast<TF>(j);
    const TF b = a + 1;
    TV acc {};

    while (k <= n)
    {
      const TF xl = (k == 0) ? TF(0) : centers[k - 1];
      const TF xr = (k == n) ? total : centers[k];
      const TV& yl = (k == 0) ? zero : values[k - 1];
      const TV& yr = (k == n) ? zero : values[k];

      const TF s = std::max(a, xl);
      const TF e = std::min(b, xr);
      if (e > s)  // implies xr > xl, so no division by zero
      {
        const TF t0 = (s - xl) / (xr - xl);
        const TF t1 = (e - xl) / (xr - xl);
        const TV f0 = yl + (yr - yl) * t0;
        const TV f1 = yl + (yr - yl) * t1;
        acc += (f0 + f1) * ((e - s) / 2);
      }

      if (xr <= b)
        k++;
      else
        break;
    }

    output[j] = acc;
  }
}


struct TestCase
{
  std::string name;
  std::vector<float> values;
  std::vector<float> lengths;
  size_t targetSize;
  std::vector<float> expectedBox;
  std::vector<float> expectedLinear;
};

std::vector<TestCase> makeTests()
{
  std::vector<TestCase> tests {
    {"empty", {}, {}, 4, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {"single sample", {1}, {2}, 4, {1, 1, 0, 0}, {0.5f, 0.5f, 0, 0}},
    {"adjacent samples", {1, 0}, {1, 1}, 3, {1, 0, 0}, {0.625f, 0.125f, 0}},
    {"eighth lengths", {1, 0}, {0.125f, 0.875f}, 2,
      {0.125f, 0}, {0.28125f, 0}},
    {"zero length", {1, 0.5f, 0}, {0, 1, 0}, 2,
      {0.5f, 0}, {0.5f, 0}},
    {"clipped input", {1}, {4}, 2, {1, 1}, {0.25f, 0.75f}},
    {"partial output", {0.5f}, {0.5f}, 2, {0.25f, 0}, {0.125f, 0}},
    {"mixed fractional samples", {0.25f, 1, 0.5f, 0, 0.75f},
      {0.625f, 1.375f, 0.875f, 1.125f, 1}, 6,
      {0.53125f, 1, 0.4375f, 0, 0.75f, 0},
      {0.388183594f, 0.858344184f, 0.463433160f, 0.159524357f, 0.474264706f, 0}},
    {"constant unit samples", {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f}, std::vector<float>(6, 1.0f), 6,
      {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f},
      {0.375f, 0.5f, 0.5f, 0.5f, 0.5f, 0.375f}},
    {"identity box", {0.25f, 0.875f, 0, 0.625f, 1.0f, 0.125f}, std::vector<float>(6, 1.0f), 6,
      {0.25f, 0.875f, 0, 0.625f, 1.0f, 0.125f},
      {0.265625f, 0.6875f, 0.1875f, 0.59375f, 0.84375f, 0.203125f}},
    {"downscale checkerboard", {0, 1.0f, 0, 1.0f, 0, 1.0f, 0, 1.0f}, std::vector<float>(8, 1.0f), 4,
      {0, 1.0f, 0, 1.0f},
      {0.125f, 0.75f, 0.25f, 0.75f}},
    {"downscale 2x ramp", {0, 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f}, std::vector<float>(8, 0.5f), 4,
      {0.0625f, 0.3125f, 0.5625f, 0.8125f},
      {0.0703125f, 0.3125f, 0.5625f, 0.6953125f}},
    {"upscale two halves", {0, 1.0f}, {2.0f, 2.0f}, 4,
      {0, 0, 1.0f, 1.0f},
      {0, 0.25f, 0.75f, 0.5f}},
    {"ramp of unit samples", {0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.0f}, std::vector<float>(8, 1.0f), 8,
      {0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.0f},
      {0.109375f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 0.734375f}},
    {"sixteen eighths", {0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.0f, 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f, 0.875f, 1.0f}, std::vector<float>(16, 0.125f), 2,
      {0.5625f, 0.5625f},
      {0.544921875f, 0.544921875f}},
    {"sub-pixel mix across boundaries", {1.0f, 0.5f, 0, 0.75f, 0.25f}, {0.375f, 0.25f, 0.125f, 0.875f, 1.25f}, 3,
      {0.6875f, 0.5625f, 0.21875f},
      {0.4482421875f, 0.56830193f, 0.155330882f}},
    {"short input partial last pixel", {0.5f, 1.0f, 0.25f}, {1.0f, 0.625f, 1.0f}, 4,
      {0.5f, 0.71875f, 0.15625f, 0},
      {0.451923077f, 0.751802885f, 0.100961538f, 0}},
    {"clipped multi sample", {1.0f, 0.5f, 0.25f}, {1.5f, 1.5f, 3.0f}, 4,
      {1.0f, 0.75f, 0.5f, 0.25f},
      {0.614583333f, 0.75f, 0.479166667f, 0.361111111f}},
    {"symmetric input", {0.25f, 0.75f, 1.0f, 0.75f, 0.25f}, {1.125f, 0.875f, 2.0f, 0.875f, 1.125f}, 6,
      {0.25f, 0.6875f, 1.0f, 1.0f, 0.6875f, 0.25f},
      {0.2275390625f, 0.687542459f, 0.913043478f, 0.913043478f, 0.687542459f, 0.2275390625f}},
    {"all zeros", {0, 0, 0}, {1.0f, 0.5f, 2.5f}, 4,
      {0, 0, 0, 0},
      {0, 0, 0, 0}},
    {"all ones eighths", std::vector<float>(16, 1.0f), std::vector<float>(16, 0.125f), 2,
      {1.0f, 1.0f},
      {0.96875f, 0.96875f}},
    {"wide then narrow", {1.0f, 0, 1.0f, 0}, {3.5f, 0.125f, 0.125f, 0.25f}, 4,
      {1.0f, 1.0f, 1.0f, 0.625f},
      {0.285714286f, 0.822044335f, 0.586206897f, 0.243534483f}},
    {"narrow samples inside one pixel", {1.0f, 0, 1.0f, 0, 1.0f, 0, 1.0f, 0}, std::vector<float>(8, 0.125f), 1,
      {0.5f},
      {0.46875f}}
  };

  TestCase maximum {"maximum target", {1}, {64}, 64, std::vector<float>(64, 1),
                    std::vector<float>(64)};
  for (size_t i = 0; i < maximum.targetSize; ++i)
  {
    const float center = static_cast<float>(i) + 0.5f;
    maximum.expectedLinear[i] = std::min(center, 64.0f - center) / 32.0f;
  }
  tests.push_back(maximum);

  // single impulse among 64 unit samples: box is one-hot, linear is a triangle
  TestCase impulse {"impulse in 64 samples", std::vector<float>(64), std::vector<float>(64, 1),
                    64, std::vector<float>(64), std::vector<float>(64)};
  impulse.values[32] = 1;
  impulse.expectedBox[32] = 1;
  impulse.expectedLinear[31] = 0.125f;
  impulse.expectedLinear[32] = 0.75f;
  impulse.expectedLinear[33] = 0.125f;
  tests.push_back(impulse);

  // 32x upscale of {1, 0.5}: ramp up to 1 at x=16, slide to 0.5 at x=48, ramp down to 0 at x=64.
  // Knots lie on pixel borders, so each pixel's mean equals the signal at its center.
  TestCase step {"upscale 32x step", {1, 0.5f}, {32, 32}, 64, std::vector<float>(64),
                 std::vector<float>(64)};
  for (size_t i = 0; i < 64; ++i)
  {
    const float x = static_cast<float>(i) + 0.5f;
    step.expectedBox[i] = i < 32 ? 1.0f : 0.5f;
    step.expectedLinear[i] = x < 16 ? x / 16
                           : x < 48 ? 1 - (x - 16) / 64
                                    : (64 - x) / 32;
  }
  tests.push_back(step);


  return tests;
}

bool checkValues(const std::string& name, const std::vector<float>& actual,
                 const std::vector<float>& expected)
{
  if (actual.size() != expected.size())
  {
    std::cerr << name << ": unexpected output size\n";
    return false;
  }
  for (size_t i = 0; i < actual.size(); ++i)
  {
    if (!std::isfinite(actual[i]) || std::abs(actual[i] - expected[i]) > 1e-5f)
    {
      std::cerr << name << ": sample " << i << " is " << actual[i]
                << ", expected " << expected[i] << '\n';
      return false;
    }
  }
  return true;
}

constexpr int pixelsPerUnit = 32;
constexpr int displayHeight = 128;

cv::Mat drawInput(const TestCase& test)
{
  const int width = static_cast<int>(test.targetSize) * pixelsPerUnit;
  cv::Mat image(displayHeight, width, CV_32FC1, cv::Scalar(0));
  int x = 0;
  for (size_t i = 0; i < test.values.size() && x < width; ++i)
  {
    const int end = x + static_cast<int>(std::lround(test.lengths[i] * pixelsPerUnit));
    if (end > x)
      cv::rectangle(image, cv::Rect(x, 0, std::min(end, width) - x, displayHeight),
                    cv::Scalar(test.values[i]), cv::FILLED);
    x = end;
  }
  return image;
}

cv::Mat drawOutput(const std::vector<float>& values)
{
  const cv::Mat samples = cv::Mat(values, true).reshape(1, 1);
  cv::Mat image;
  cv::resize(samples, image, cv::Size(static_cast<int>(values.size()) * pixelsPerUnit,
                                     displayHeight), 0, 0, cv::INTER_NEAREST);
  return image;
}

bool checkImages(const TestCase& test, const cv::Mat& input, const cv::Mat& box,
                 const cv::Mat& linear, const cv::Mat& combined)
{
  const int width = static_cast<int>(test.targetSize) * pixelsPerUnit;
  if (input.size() != cv::Size(width, displayHeight) || box.size() != input.size() ||
      linear.size() != input.size() || combined.size() != cv::Size(width, 3 * displayHeight))
  {
    std::cerr << test.name << ": unexpected image size\n";
    return false;
  }
  const cv::Mat* images[] = {&input, &box, &linear};
  for (int i = 0; i < 3; ++i)
  {
    if (cv::norm(combined.rowRange(i * displayHeight, (i + 1) * displayHeight),
                 *images[i], cv::NORM_INF) != 0)
    {
      std::cerr << test.name << ": unexpected combined image section " << i << '\n';
      return false;
    }
  }
  size_t sample = 0;
  int end = 0;
  for (int x = 0; x < width; ++x)
  {
    while (sample < test.lengths.size() && end <= x)
    {
      end += static_cast<int>(std::lround(test.lengths[sample] * pixelsPerUnit));
      ++sample;
    }
    const float expectedInput = end > x ? test.values[sample - 1] : 0;
    const size_t outputIndex = static_cast<size_t>(x / pixelsPerUnit);
    if (std::abs(input.at<float>(0, x) - expectedInput) > 1e-5f ||
        std::abs(box.at<float>(0, x) - test.expectedBox[outputIndex]) > 1e-5f ||
        std::abs(linear.at<float>(0, x) - test.expectedLinear[outputIndex]) > 1e-5f)
    {
      std::cerr << test.name << ": unexpected display pixel at x=" << x << '\n';
      return false;
    }
  }
  return true;
}

int main(int argc, char** argv)
{
  const bool checkOnly = argc == 2 && std::string(argv[1]) == "--check";
  if (argc > 1 && !checkOnly)
  {
    std::cerr << "Usage: " << argv[0] << " [--check]\n";
    return 1;
  }

  for (const auto& test : makeTests())
  {
    std::vector<float> outputBox;
    std::vector<float> outputLinear;
    interpolateBox1d(test.values, test.lengths, test.targetSize, outputBox);
    interpolateLinear1d(test.values, test.lengths, test.targetSize, outputLinear);

    if (!checkValues(test.name + " box", outputBox, test.expectedBox) ||
        !checkValues(test.name + " linear", outputLinear, test.expectedLinear))
      return 1;

    const cv::Mat input = drawInput(test);
    const cv::Mat box = drawOutput(outputBox);
    const cv::Mat linear = drawOutput(outputLinear);
    cv::Mat combined;
    cv::vconcat(std::vector<cv::Mat>{input, box, linear}, combined);
    if (!checkImages(test, input, box, linear, combined))
      return 1;

    std::cout << test.name << ": passed" << std::endl;
    if (!checkOnly)
    {
      cv::imshow("interpolation", combined);
      const int key = cv::waitKey(0);
      if (key == 27 || key == 'q' || key == 'Q')
        break;
    }
  }

  return 0;
}