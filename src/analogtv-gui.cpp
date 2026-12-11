#include "precomp.hpp"

#include "analogtv.hpp"
#include "utils.hpp"
#include "source.hpp"
#include "output.hpp"
#include "control.hpp"
#include "json_settings.hpp"
#include "control_window.hpp"

#include <QtWidgets/QApplication>

const double POWERDOWN_DURATION = 1.0;
const double minBrightness = -1.5;


int main(int argc, char** argv)
{
  if (argc != 2)
  {
    std::cerr << "Usage: analogtv-gui <settings.json>" << std::endl;
    return 1;
  }

  // Constructed first (and so destroyed last) so that OpenCV's Qt-based highgui
  // backend, used by "outputs", always has a live QApplication session.
  QApplication app(argc, argv);

  std::string jsonPath = argv[1];

  atv::AppSettings settings = atv::loadSettings(jsonPath);
  atv::Log::setVerbosity(settings.verbosity);
  atv::Log::setProgName("analogtv-gui");

  int seed = settings.seed;
  if (seed == 0)
  {
    auto tp = std::chrono::high_resolution_clock::now().time_since_epoch();
    seed = static_cast<int>(tp.count());
  }
  cv::RNG rng(seed);

  // Create sources
  std::vector<std::shared_ptr<atv::Source>> sources;
  for (const auto& s : settings.sources)
  {
    sources.push_back(atv::Source::create(s));
  }

  cv::Size outSize = settings.size;
  if (!outSize.width)
    outSize.width = 640;
  if (!outSize.height)
    outSize.height = 480;

  // can't be odd
  outSize.width &= ~1;
  outSize.height &= ~1;

  // Build channels from config
  std::vector<atv::ChanSetting> channels;
  for (const auto& chCfg : settings.channels)
  {
    atv::ChanSetting ch;
    ch.noise_level = chCfg.noise_level;

    for (const auto& recCfg : chCfg.receptions)
    {
      atv::AnalogReception rec;
      rec.properties.setValue("ofs",       recCfg.ofs);
      rec.properties.setValue("level",     recCfg.level);
      rec.properties.setValue("multipath", recCfg.multipath);
      rec.properties.setValue("freqerr",   recCfg.freqerr);
      ch.receptions.push_back(rec);
      ch.sources.push_back(sources.at(recCfg.sourceIndex));
    }

    channels.push_back(ch);
  }

  // Create outputs
  std::vector<std::shared_ptr<atv::Output>> outputs;
  for (const auto& s : settings.outputs)
  {
    outputs.push_back(atv::Output::create(s, outSize, settings.fps));
  }

  // Create TV
  atv::SetTopBox tv(seed, outSize.width, outSize.height);

  int currentChannel = settings.startChannel;
  if (currentChannel < 0 || currentChannel >= static_cast<int>(channels.size()))
  {
    currentChannel = 0;
  }

  atv::ChanSetting* currentChannelPtr = &channels[currentChannel];

  atv::Knobs knobs = settings.knobs;
  atv::ControlWindow window(knobs, *currentChannelPtr, sources, static_cast<int>(channels.size()), settings.autoOn);
  window.show();

  QObject::connect(&window, &atv::ControlWindow::knobChanged,
    [&knobs](const QString& name, double value)
    {
      knobs.properties.setValue(name.toStdString(), value);
    });

  QObject::connect(&window, &atv::ControlWindow::chanParamChanged,
    [&currentChannelPtr](const QString& name, double value)
    {
      currentChannelPtr->properties.setValue(name.toStdString(), value);
    });

  QObject::connect(&window, &atv::ControlWindow::receptionParamChanged,
    [&currentChannelPtr](int index, const QString& name, double value)
    {
      currentChannelPtr->receptions.at(index).properties.setValue(name.toStdString(), value);
    });

  QObject::connect(&window, &atv::ControlWindow::receptionSourceChanged,
    [&currentChannelPtr, &sources](int index, int sourceIndex)
    {
      currentChannelPtr->sources.at(index) = sources.at(sourceIndex);
    });

  QObject::connect(&window, &atv::ControlWindow::sourceParamChanged,
    [&currentChannelPtr](int index, const QString& name, double value)
    {
      currentChannelPtr->sources.at(index)->properties.setValue(name.toStdString(), value);
    });

  bool pendingChannelSwitch = false;
  QObject::connect(&window, &atv::ControlWindow::channelSwitchRequested,
    [&currentChannel, &currentChannelPtr, &channels, &pendingChannelSwitch, &window](int channelIndex)
    {
      if (channelIndex >= 0 && channelIndex < static_cast<int>(channels.size()) && channelIndex != currentChannel)
      {
        currentChannel = channelIndex;
        currentChannelPtr = &channels[currentChannel];
        pendingChannelSwitch = true;
        window.setChannel(*currentChannelPtr);
      }
    });

  int frameCounter = 0, turnOnFrame = 0;

  bool isOn = settings.autoOn;
  bool isPoweringDown = false;
  int transitionStartFrame = 0;
  double transitionStartBrightness = minBrightness;

  const int powerDownDurationFrames = static_cast<int>(POWERDOWN_DURATION * settings.fps);

  QObject::connect(&window, &atv::ControlWindow::powerToggled, [&](bool on)
  {
    // from off to on
    if (on && !isOn)
    {
      isOn = true;
      isPoweringDown = false;
      turnOnFrame = frameCounter;
      knobs.brightness = transitionStartBrightness;
    }
    // vice versa: from on to off
    else if (!on && isOn)
    {
      isOn = false;
      isPoweringDown = true;
      transitionStartFrame = frameCounter;
      transitionStartBrightness = knobs.brightness;
    }
  });

  bool done = false;
  QObject::connect(&window, &atv::ControlWindow::quitRequested, [&]()
  {
    done = true;
  });

  cv::Mat4b outBuffer(outSize);

  const auto frameInterval = std::chrono::milliseconds(1000 / settings.fps);
  const auto loopStart = std::chrono::steady_clock::now();

  const bool benchmark = atv::Log::getVerbosity() >= 2;
  atv::Timing loopTiming{"GUI loop"};
  atv::Timing processEventsTiming{"GUI process events"};
  atv::Timing sourcesTiming{"GUI source update"};
  atv::Timing drawTiming{"GUI draw"};
  atv::Timing outputTiming{"GUI output send"};
  atv::Timing waitTiming{"GUI frame wait"};

  while (!done)
  {
    const auto loopIterationStart = benchmark
      ? std::chrono::steady_clock::now()
      : std::chrono::steady_clock::time_point{};

    const auto processEventsStart = benchmark
      ? std::chrono::steady_clock::now()
      : std::chrono::steady_clock::time_point{};
    app.processEvents();
    if (benchmark)
      processEventsTiming.add(std::chrono::steady_clock::now() - processEventsStart);

    // real elapsed time, kept flowing regardless of the TV's power state
    double curTime = static_cast<double>(frameCounter) / settings.fps;

    knobs.timeSinceStart = static_cast<double>(frameCounter - turnOnFrame) / settings.fps;
    if (isPoweringDown)
    {
      int elapsed = frameCounter - transitionStartFrame;
      if (elapsed >= powerDownDurationFrames)
      {
        isPoweringDown = false;
        knobs.brightness = minBrightness;
      }
      else
      {
        double rate = static_cast<double>(elapsed) / powerDownDurationFrames;
        knobs.brightness = transitionStartBrightness + (minBrightness - transitionStartBrightness) * rate;
      }
    }

    tv.setKnobs(knobs);

    bool switchChannel = pendingChannelSwitch;
    pendingChannelSwitch = false;

    // while fully off, don't touch sources or render a frame, just send a black one; curTime keeps flowing regardless
    if (isOn || isPoweringDown)
    {
      const auto sourcesStart = benchmark
        ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
      atv::ChanSetting& curChannel = channels[currentChannel];
      for (size_t i = 0; i < curChannel.receptions.size(); i++)
      {
        atv::AnalogReception& rec = curChannel.receptions[i];
        curChannel.sources[i]->update(rec.input, curTime);
        rec.update(rng);
      }
      if (benchmark)
        sourcesTiming.add(std::chrono::steady_clock::now() - sourcesStart);

      const auto drawStart = benchmark
        ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
      outBuffer = tv.draw(curChannel.noise_level, switchChannel, curChannel.receptions);
      if (benchmark)
        drawTiming.add(std::chrono::steady_clock::now() - drawStart);
    }
    else
    {
      outBuffer.setZero();
    }

    const auto outputStart = benchmark
      ? std::chrono::steady_clock::now()
      : std::chrono::steady_clock::time_point{};
    for (const auto &o : outputs)
    {
      o->send(outBuffer);
    }
    if (benchmark)
      outputTiming.add(std::chrono::steady_clock::now() - outputStart);

    frameCounter++;

    const auto waitStart = benchmark
      ? std::chrono::steady_clock::now()
      : std::chrono::steady_clock::time_point{};
    // wait for the next scheduled slot; if a frame took longer than frameInterval, skip ahead
    // instead of trying to catch up on missed slots one by one
    auto elapsed = std::chrono::steady_clock::now() - loopStart;
    long long nextSlot = elapsed / frameInterval + 1;
    std::this_thread::sleep_until(loopStart + nextSlot * frameInterval);
    if (benchmark)
    {
      waitTiming.add(std::chrono::steady_clock::now() - waitStart);
      loopTiming.add(std::chrono::steady_clock::now() - loopIterationStart);
    }
  }

  return 0;
}
