/* analogtv, Copyright (c) 2003-2018 Trevor Blackwell <tlb@tlb.org>
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation.  No representations are made about the suitability of this
 * software for any purpose.  It is provided "as is" without express or
 * implied warranty.
 */

#pragma once

#include "precomp.hpp"
#include "analogtv_common.hpp"
#include "analogtv_input.hpp"

#include "utils.hpp"

namespace atv
{


struct AnalogReception
{
  AnalogInput input;

  double ofs;       // offset in samples, 0 to ANALOGTV_SIGNAL_LEN-1, default 0
  double level;     // 0.05 to 2.0, default 0.3
  double multipath; // 0.0 to 1.0, default 0.0
  double freqerr;   // -3.0 to 3.0, default 0.0, only for ghosting stations
  bool hfloss_enable; // whether to enable hfloss, default false (high-frequency loss???)

  double ghostfir[ANALOGTV_GHOSTFIR_LEN];
  // used to update ghostfir
  double ghostfir2[ANALOGTV_GHOSTFIR_LEN];

  double hfloss;
  // used to update hfloss
  double hfloss2;

  void update(cv::RNG& rng);

  const Properties properties;

public:
  AnalogReception()
    : ofs(), level(), multipath(), freqerr(),
      hfloss_enable(),
      hfloss(), hfloss2(),
      properties({
      //            data type                 gui type   min                      max  default          description   pointer
      {"ofs",
        {PropertyType::Double, ControlType::IntSpin,     0.0, ANALOGTV_SIGNAL_LEN-1.0,     0.0,             "Offset in samples",           &ofs}},
      {"level",
        {PropertyType::Double, ControlType::DoubleSpin, 0.01,                     2.0,     0.3,                  "Signal level",         &level}},
      {"multipath",
        {PropertyType::Double, ControlType::DoubleSpin,  0.0,                     1.0,     0.0,                     "Multipath",     &multipath}},
      {"freqerr",
        {PropertyType::Double, ControlType::DoubleSpin, -3.0,                     3.0,     0.0,               "Frequency error",       &freqerr}},
      {"hfloss_enable",
        {  PropertyType::Bool, ControlType::CheckBox,    0.0,                     1.0,     0.0, "Enable hfloss (for multipath)", &hfloss_enable}},
    })
  {
    std::fill_n(ghostfir, ANALOGTV_GHOSTFIR_LEN, 0.0);
    std::fill_n(ghostfir2, ANALOGTV_GHOSTFIR_LEN, 0.0);
  }

  AnalogReception& operator=(const AnalogReception& other)
  {
    if (this != &other)
    {
      ofs = other.ofs;
      level = other.level;
      multipath = other.multipath;
      freqerr = other.freqerr;
      hfloss_enable = other.hfloss_enable;
      hfloss = other.hfloss;
      hfloss2 = other.hfloss2;
      std::copy_n(other.ghostfir, ANALOGTV_GHOSTFIR_LEN, ghostfir);
      std::copy_n(other.ghostfir2, ANALOGTV_GHOSTFIR_LEN, ghostfir2);
      // paramInfos pointers already point to this->members, no need to reinit
    }
    return *this;
  }

  AnalogReception(const AnalogReception& other)
      : AnalogReception()
  {
    *this = other;
  }
};


struct Knobs
{
  double timeSinceStart; // in seconds, should not be changed manually
  double brightness; // brightness: -0.75 to 1.0, default 1.5 or 3.0 (?)
  double tint;       // 0 to 360, default 5
  double color;      // 0 to 4.0 or 5.0, default 0.7
  double contrast;   // 0 to 5.0, default 1.5
  double height;     // default 1.0
  double width;      // default 1.0
  double squish;     // default 0.0

  double shrinkpulseProbability; // default 0.01

  double horizontalDesync; // -5.0 to 5.0, default 0.0
  double squeezeBottom;    // -1.0 to 4.0, default 0.0

  bool useFlutterHorizontalDesync; // default false

  int channelChangeCycles; // default 200000, number of cycles to change channel

  double lineSharpness; // default 1.0
  bool useLanczos4;     // default true
  bool useRampForMaskIntensity; // default true

  const Properties properties;

  Knobs()
    : timeSinceStart(0.0), brightness(1.5), tint(5.0), color(0.7), contrast(1.5),
      height(1.0), width(1.0), squish(0.0),
      shrinkpulseProbability(0.01),
      horizontalDesync(0.0), squeezeBottom(0.0),
      useFlutterHorizontalDesync(false),
      channelChangeCycles(200000),
      lineSharpness(1.0),
      useLanczos4(true),
      useRampForMaskIntensity(true),
      properties({
        //            data type         GUI control type    min         max     default  description                     pointer
        {"timeSinceStart",
          {PropertyType::Double, ControlType::DoubleSpin,   0.0,     1000.0,       0.0, "Time since start, seconds",     &timeSinceStart}},
        {"brightness",
          {PropertyType::Double, ControlType::DoubleSpin, -0.75,        1.0,       0.0, "Brightness",                    &brightness}},
        {"tint",
          {PropertyType::Double, ControlType::Dial,         0.0,      360.0,       5.0, "Tint",                          &tint}},
        {"color",
          {PropertyType::Double, ControlType::DoubleSpin,   0.0,        5.0,       0.7, "Color",                         &color}},
        {"contrast",
          {PropertyType::Double, ControlType::DoubleSpin,   0.0,        5.0,       1.5, "Contrast",                      &contrast}},
        {"height",
          {PropertyType::Double, ControlType::DoubleSpin,   0.5,        8.0,       1.0, "Height",                        &height}},
        {"width",
          {PropertyType::Double, ControlType::DoubleSpin,   0.5,        2.0,       1.0, "Width",                         &width}},
        {"squish",
          {PropertyType::Double, ControlType::DoubleSpin,   0.0,        1.0,       0.0, "Squish",                        &squish}},
        {"shrinkpulseProbability",
          {PropertyType::Double, ControlType::DoubleSpin,   0.0,        1.0,      0.01, "Shrink pulse probability",     &shrinkpulseProbability}},
        {"horizontalDesync",
          {PropertyType::Double, ControlType::DoubleSpin,  -5.0,        5.0,       0.0, "Horizontal desync",             &horizontalDesync}},
        {"squeezeBottom",
          {PropertyType::Double, ControlType::DoubleSpin,  -1.0,        4.0,       0.0, "Squeeze bottom",                &squeezeBottom}},
        {"useFlutterHorizontalDesync",
          {PropertyType::Bool,   ControlType::CheckBox,     0.0,        1.0,       0.0, "Use flutter horizontal desync", &useFlutterHorizontalDesync}},
        {"channelChangeCycles",
          {PropertyType::Int,    ControlType::IntSpin,      0.0, 8000'000.0, 200'000.0, "Channel change cycles",         &channelChangeCycles}},
        {"lineSharpness",
          {PropertyType::Double, ControlType::DoubleSpin,   0.1,        2.0,       1.0, "Line sharpness",                &lineSharpness}},
        {"useLanczos4",
          {PropertyType::Bool,   ControlType::CheckBox,     0.0,        1.0,       1.0, "Use Lanczos4",                  &useLanczos4}},
        {"useRampForMaskIntensity",
          {PropertyType::Bool,   ControlType::CheckBox,     0.0,        1.0,       1.0, "Use ramp for mask intensity",   &useRampForMaskIntensity}}
      })
  { }

  Knobs(const Knobs& other)
    : Knobs()
  {
    *this = other;
  }

  Knobs& operator=(const Knobs& other)
  {
    if (this != &other)
    {
      timeSinceStart = other.timeSinceStart;
      brightness = other.brightness;
      tint = other.tint;
      color = other.color;
      contrast = other.contrast;
      height = other.height;
      width = other.width;
      squish = other.squish;
      shrinkpulseProbability = other.shrinkpulseProbability;
      horizontalDesync = other.horizontalDesync;
      squeezeBottom = other.squeezeBottom;
      useFlutterHorizontalDesync = other.useFlutterHorizontalDesync;
      channelChangeCycles = other.channelChangeCycles;
      lineSharpness = other.lineSharpness;
      useLanczos4 = other.useLanczos4;
      useRampForMaskIntensity = other.useRampForMaskIntensity;
    }
    return *this;
  }
};


struct Receiver
{
public:
  cv::RNG rng;

  // if set, some portion of noise is added before channel switch
  int channel_change_cycles;

  Receiver(uint64_t seed);

  // returns rx_signal_level
  void receive(double noiselevel, bool switchChannel, const std::vector<AnalogReception>& receptions, std::vector<float>& rx_signal);
  static double get_rx_signal_level(double noiselevel, const std::vector<AnalogReception>& receptions);

private:
  static void init_signal(double noiselevel, unsigned start, unsigned end, unsigned randVal, std::vector<float>& rx_signal);
  static void transit_channels(const AnalogReception& rec, unsigned start, int skip, unsigned randVal, std::vector<float>& rx_signal);
  static void add_signal(const AnalogReception& rec, unsigned start, unsigned end, int skip, std::vector<float>& rx_signal);
};


/*
  The rest of this should be considered mostly opaque to the analogtv module.
 */

struct AnalogTV
{
private:
#if 0
  unsigned int onscreen_signature[ANALOGTV_V];
#endif

  // these params are set and used internally

  int usewidth, useheight;

  int outWidth, outHeight;

  float crtload[ANALOGTV_V];

  unsigned int gamma_correction_table[ANALOGTV_CV_MAX];

  float tint_i, tint_q;

  int cur_hsync;
  int line_hsync[ANALOGTV_V];
  int cur_vsync;
  double cb_phase[4];
  double line_cb_phase[ANALOGTV_V][4];

  std::vector<float> vert_intensities;

  float height_scale;

  cv::RNG rng;

  // can be set individually for every frame from outside
  float tint_control, color_control, brightness_control, contrast_control;
  float height_control, width_control, squish_control;
  float horiz_desync;
  float squeezebottom;

  float time_since_beginning;

  /* For fast display, set fakeit_top, fakeit_bot to
     the scanlines (0..ANALOGTV_V) that can be preserved on screen.
     fakeit_scroll is the number of scan lines to scroll it up,
     or 0 to not scroll at all. It will DTRT if asked to scroll from
     an offscreen region.
  */
  // int fakeit_top;
  // int fakeit_bot;
  // int fakeit_scroll;
  // int redraw_all;

  int flutter_horiz_desync;
  //int flutter_tint;

  /* Add hash (in the radio sense, not the programming sense.) These
     are the small white streaks that appear in quasi-regular patterns
     all over the screen when someone is running the vacuum cleaner or
     the blender. We also set shrinkpulse for one period which
     squishes the image horizontally to simulate the temporary line
     voltate drop when someone turns on a big motor */
 // double hashnoise_rpm;
 // int hashnoise_counter;
 // int hashnoise_times[ANALOGTV_V];
 // int hashnoise_signal[ANALOGTV_V];

  // This functionality was replaced by shrinkpulse_probability
  // int hashnoise_on;
  // int hashnoise_enable;

  float shrinkpulse_probability;

  float line_sharpness;
  bool useLanczos4;
  bool useRampForMaskIntensity;

  cv::Mat rawRgbBuffer;

public:

  AnalogTV(uint64_t seed = 0);
  void configureSize(int outWidth, int outHeight);
  void draw_signal(const std::vector<float>& rx_signal, double rx_signal_level, cv::Mat4b outBuffer);

  void set_knobs(const Knobs& knobs);

private:

  struct analogtv_yiq_s
  {
    float y,i,q;
  };

  void  ntsc_to_yiq(const std::vector<float>& rx_signal, double line_cb_phase[4], unsigned int signal_offset, int start, int end,
                    float agclevel,
                    std::vector<analogtv_yiq_s>& it_yiq) const;
  void  sync(const std::vector<float>& rx_signal, float agclevel);

  void parallel_for_get_raw_rgb(const cv::Range& range, const std::vector<float>& rx_signal, float agclevel);
};


struct SetTopBox
{
public:
  atv::AnalogTV tv;
  atv::Receiver receiver;
  // pre-allocated received signal and rendered image frame
  std::vector<float> rxSignal;
  cv::Mat4b outBuffer;

  SetTopBox(uint64_t seed, int outWidth, int outHeight);

  void resize(int outWidth, int outHeight);

  void setKnobs(const Knobs& knobs);
  cv::Mat4b draw(double noiselevel, bool switchChannel, const std::vector<AnalogReception>& receptions);
};

} // ::atv
