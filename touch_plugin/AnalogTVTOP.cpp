/* Analog TV TOP - TouchDesigner wrapper around the analogtv engine from src/ */

#include "AnalogTVTOP.h"
#include "control.hpp"

#include <opencv2/core.hpp>

#include <algorithm>
#include <cstring>
#include <limits>
#include <string>

// Output size used when the node has no suggested size
static const int kFallbackWidth = 640;
static const int kFallbackHeight = 480;

// The state frame counter is converted to seconds at this rate: for the source timestamp overlay and the turn-on time
static const double kStateFps = 60.0;

// Seed of the analog TV object and its random generator; fixed so that the same state gives the same frame
static const uint64_t kTVSeed = 1;

static const int kInputsPerChannel = 2;
static const int kNumInputs = 4;

static const char* kNoiseParam[2] = { "Ch0noise", "Ch1noise" };
static const char* kNoiseLabel[2] = { "Channel 0 noise", "Channel 1 noise" };
static const char* kInputPage[kNumInputs] = { "Input 0/0", "Input 0/1", "Input 1/0", "Input 1/1" };

static std::string inputParam(int index, const char* suffix)
{
	return "Input" + std::to_string(index) + suffix;
}

static void addFloatParam(OP_ParameterManager* manager, const std::string& name, const char* label, const char* page,
	double defaultValue, double minValue, double maxValue)
{
	OP_NumericParameter p;
	p.name = name.c_str();
	p.label = label;
	p.page = page;
	p.defaultValues[0] = defaultValue;
	p.minSliders[0] = minValue;
	p.maxSliders[0] = maxValue;
	p.minValues[0] = minValue;
	p.maxValues[0] = maxValue;
	p.clampMins[0] = true;
	p.clampMaxes[0] = true;
	manager->appendFloat(p);
}

static void addIntParam(OP_ParameterManager* manager, const std::string& name, const char* label, const char* page,
	int defaultValue, int minValue, int maxValue)
{
	OP_NumericParameter p;
	p.name = name.c_str();
	p.label = label;
	p.page = page;
	p.defaultValues[0] = defaultValue;
	p.minSliders[0] = minValue;
	p.maxSliders[0] = maxValue;
	p.minValues[0] = minValue;
	p.maxValues[0] = maxValue;
	p.clampMins[0] = true;
	p.clampMaxes[0] = true;
	manager->appendInt(p);
}

static void addToggleParam(OP_ParameterManager* manager, const std::string& name, const char* label, const char* page,
	bool defaultValue)
{
	OP_NumericParameter p;
	p.name = name.c_str();
	p.label = label;
	p.page = page;
	p.defaultValues[0] = defaultValue ? 1.0 : 0.0;
	manager->appendToggle(p);
}

// Adds a parameter whose data type, min, max and default value are taken from the properties.
// The label is the property description unless one is given explicitly.
static void addPropertyParam(OP_ParameterManager* manager, const atv::Properties& properties, const char* key,
	const std::string& name, const char* page, const char* explicitLabel = nullptr)
{
	const atv::PropertyInfo& info = properties.at(key);
	const char* label = explicitLabel ? explicitLabel : info.description.c_str();
	switch (info.type)
	{
	case atv::PropertyType::Double:
		addFloatParam(manager, name, label, page, info.defaultValue, info.min, info.max);
		break;
	case atv::PropertyType::Int:
		addIntParam(manager, name, label, page, int(info.defaultValue), int(info.min), int(info.max));
		break;
	case atv::PropertyType::Bool:
		addToggleParam(manager, name, label, page, info.defaultValue != 0.0);
		break;
	}
}

extern "C"
{

DLLEXPORT
void
FillTOPPluginInfo(TOP_PluginInfo *info)
{
	if (!info->setAPIVersion(TOPCPlusPlusAPIVersion))
		return;

	info->executeMode = TOP_ExecuteMode::CPUMem;

	info->customOPInfo.opType->setString("Analogtv");
	info->customOPInfo.opLabel->setString("Analog TV");
	info->customOPInfo.opIcon->setString("ATV");

	info->customOPInfo.authorName->setString("Rostislav Vasilikhin");
	info->customOPInfo.authorEmail->setString("savuor@gmail.com");

	// Inputs 0-1 feed channel 1, inputs 2-3 feed channel 2; a channel without inputs shows a placeholder
	info->customOPInfo.minInputs = 0;
	info->customOPInfo.maxInputs = kNumInputs;

	info->customOPInfo.opHelpURL->setString("https://github.com/savuor/analogtv-xscr");
}

DLLEXPORT
TOP_CPlusPlusBase*
CreateTOPInstance(const OP_NodeInfo* info, TOP_Context* context)
{
	return new AnalogTVTOP(info, context);
}

DLLEXPORT
void
DestroyTOPInstance(TOP_CPlusPlusBase* instance, TOP_Context * /* context */)
{
	delete (AnalogTVTOP*)instance;
}

};

AnalogTVTOP::AnalogTVTOP(const OP_NodeInfo* /* info */, TOP_Context* context) :
	myStateFrame(0),
	myTurnOnStateFrame(0),
	mySwitchPending(false),
	myTurnOnPending(false),
	myContext(context),
	myActiveChannel(0),
	myOutWidth(0),
	myOutHeight(0),
	myRng(kTVSeed)
{
}

AnalogTVTOP::~AnalogTVTOP()
{
}

void
AnalogTVTOP::getGeneralInfo(TOP_GeneralInfo* ginfo, const OP_Inputs* /* inputs */, void* /* reserved1 */)
{
	ginfo->cookEveryFrameIfAsked = true;
}

void
AnalogTVTOP::updateChannelLayout(int channel, const OP_Inputs* inputs)
{
	std::vector<int> connected;
	for (int k = 0; k < kInputsPerChannel; ++k)
	{
		int index = channel * kInputsPerChannel + k;
		if (index < inputs->getNumInputs() && inputs->getInputTOP(index))
		{
			connected.push_back(index);
		}
	}

	ChannelState& state = myChannels[channel];
	if (state.built && connected == state.connected)
	{
		return;
	}

	// Without connected inputs, a single placeholder reception is used
	state.built = true;
	state.connected = connected;
	state.paramIndex = connected.empty() ? std::vector<int>{ channel * kInputsPerChannel } : connected;
	state.receptions.clear();
	state.sources.clear();
	state.receptions.reserve(state.paramIndex.size());
	state.appliedOfs.assign(state.paramIndex.size(), std::numeric_limits<double>::quiet_NaN());
	state.sources.reserve(state.paramIndex.size());
	for (size_t i = 0; i < state.paramIndex.size(); ++i)
	{
		state.receptions.emplace_back();
		state.sources.push_back(std::make_unique<atv::ImageSource>());
	}
}

void
AnalogTVTOP::execute(TOP_Output* output, const OP_Inputs* inputs, void* /* reserved1 */)
{
	myStateFrame++;

	// Pulses are one-frame events: consume them here
	const bool switchChannel = mySwitchPending.exchange(false);
	if (myTurnOnPending.exchange(false))
	{
		myTurnOnStateFrame = myStateFrame;
	}
	if (switchChannel)
	{
		myActiveChannel = 1 - myActiveChannel;
	}

	// Output size comes from the node's Common page resolution, rounded down to even as in the GUI
	OP_TextureDesc sizeDesc;
	output->getSuggestedOutputDesc(&sizeDesc, nullptr);
	int width = sizeDesc.width > 0 ? (int)sizeDesc.width : kFallbackWidth;
	int height = sizeDesc.height > 0 ? (int)sizeDesc.height : kFallbackHeight;
	width = std::max(2, width & ~1);
	height = std::max(2, height & ~1);

	//TODO: now we can use myTV->configureSize(width, height) instead of recreating the object
	if (!myTV || width != myOutWidth || height != myOutHeight)
	{
		myTV = std::make_unique<atv::SetTopBox>(kTVSeed, width, height);
		myOutWidth = width;
		myOutHeight = height;
	}

	for (int channel = 0; channel < 2; ++channel)
	{
		updateChannelLayout(channel, inputs);
	}

	atv::Knobs knobs;
	knobs.timeSinceStart = (myStateFrame - myTurnOnStateFrame) / kStateFps;
	knobs.brightness = inputs->getParDouble("Brightness");
	knobs.tint = inputs->getParDouble("Tint");
	knobs.color = inputs->getParDouble("Color");
	knobs.contrast = inputs->getParDouble("Contrast");
	knobs.height = inputs->getParDouble("Tvheight");
	knobs.width = inputs->getParDouble("Tvwidth");
	knobs.squish = inputs->getParDouble("Squish");
	knobs.shrinkpulseProbability = inputs->getParDouble("Shrinkprob");
	knobs.useFlutterHorizontalDesync = inputs->getParInt("Flutter") != 0;
	//TODO: if flutter is on then horizontal desync is updated every frame, need to mention that in some docs
	knobs.horizontalDesync = inputs->getParDouble("Hdesync");
	knobs.squeezeBottom = inputs->getParDouble("Squeezebottom");
	knobs.channelChangeCycles = inputs->getParInt("Chcycles");
	knobs.lineSharpness = inputs->getParDouble("Linesharpness");
	knobs.useLanczos4 = inputs->getParInt("Uselanczos4") != 0;
	knobs.useRampForMaskIntensity = inputs->getParInt("Userampformaskintensity") != 0;
	myTV->setKnobs(knobs);

	// Only the displayed channel is updated, as in the GUI
	ChannelState& state = myChannels[myActiveChannel];
	const double stateTime = myStateFrame / kStateFps;

	OP_TOPInputDownloadOptions opts;
	opts.pixelFormat = OP_PixelFormat::BGRA8Fixed;
	// OpenCV rows go top to bottom, TD textures go bottom to top
	opts.verticalFlip = true;

	for (size_t i = 0; i < state.receptions.size(); ++i)
	{
		atv::AnalogReception& rec = state.receptions[i];
		const int index = state.paramIndex[i];
		// ofs is state (the engine adds freqerr each frame), so the parameter is written only when it changes
		const double ofsParam = inputs->getParDouble(inputParam(index, "ofs").c_str());
		if (ofsParam != state.appliedOfs[i])
		{
			rec.ofs = ofsParam;
			state.appliedOfs[i] = ofsParam;
		}
		rec.level = inputs->getParDouble(inputParam(index, "level").c_str());
		rec.multipath = inputs->getParDouble(inputParam(index, "multipath").c_str());
		rec.freqerr = inputs->getParDouble(inputParam(index, "freqerr").c_str());
		rec.hfloss_enable = inputs->getParInt(inputParam(index, "hfloss").c_str()) != 0;

		atv::ImageSource& source = *state.sources[i];
		source.displayTimestamp = inputs->getParInt(inputParam(index, "displaytimestamp").c_str()) != 0;
		source.vertUnderscan = inputs->getParDouble(inputParam(index, "vertunderscan").c_str());
		source.horizUnderscan = inputs->getParDouble(inputParam(index, "horizunderscan").c_str());
		source.lineOverscan = inputs->getParInt(inputParam(index, "lineoverscan").c_str());
		source.filter_enabled = inputs->getParInt(inputParam(index, "filterenabled").c_str()) != 0;
		source.vertical_smoothing = inputs->getParInt(inputParam(index, "verticalsmoothing").c_str()) != 0;
		source.do_ssavi = inputs->getParInt(inputParam(index, "dossavi").c_str()) != 0;
		source.do_cb = inputs->getParInt(inputParam(index, "docb").c_str()) != 0;
		if (!state.connected.empty())
		{
			const OP_TOPInput* input = inputs->getInputTOP(state.connected[i]);
			OP_SmartRef<OP_TOPDownloadResult> res;
			if (input)
			{
				res = input->downloadTexture(opts, nullptr);
			}
			if (res && res->getData() && res->textureDesc.width > 0 && res->textureDesc.height > 0)
			{
				const int w = res->textureDesc.width;
				const int h = res->textureDesc.height;
				if (res->size >= uint64_t(w) * h * 4)
				{
					// The source image is reused; copyTo keeps its memory while the size matches
					cv::Mat4b frame(h, w, (cv::Vec4b*)res->getData());
					frame.copyTo(source.img);
					source.needResize = true;
				}
			}
		}
		source.update(rec.input, stateTime);
		rec.update(myRng);
	}

	const double noise = inputs->getParDouble(kNoiseParam[myActiveChannel]);
	cv::Mat4b frame = myTV->draw(noise, switchChannel, state.receptions);
	if (frame.empty() || frame.cols != width || frame.rows != height)
	{
		return;
	}

	// Output buffer is created per frame, as the SDK expects: uploadBuffer takes ownership of it
	uint64_t bufferSize = uint64_t(width) * height * 4;
	OP_SmartRef<TOP_Buffer> buf = myContext->createOutputBuffer(bufferSize, TOP_BufferFlags::None, nullptr);
	cv::Mat4b dst(height, width, (cv::Vec4b*)buf->data);
	frame.copyTo(dst);

	TOP_UploadInfo uploadInfo;
	uploadInfo.textureDesc.width = width;
	uploadInfo.textureDesc.height = height;
	uploadInfo.textureDesc.texDim = OP_TexDim::e2D;
	uploadInfo.textureDesc.pixelFormat = OP_PixelFormat::BGRA8Fixed;
	// The buffer is top row first, as the engine draws it
	uploadInfo.firstPixel = TOP_FirstPixel::TopLeft;

	output->uploadBuffer(&buf, uploadInfo, nullptr);
}

void
AnalogTVTOP::setupParameters(OP_ParameterManager* manager, void* /* reserved1 */)
{
	// Min, max and default values of the common settings are taken from the knobs properties
	const atv::Knobs knobs;

	// Common settings of the analog TV
	const char* page = "TV";
	
	const std::pair<const char*, const char*> commonParams[] = {
		// Color settings
		{"tint", "Tint"},
		{"color", "Color"},
		{"brightness", "Brightness"},
		{"contrast", "Contrast"},
		// TV geometry settings
		{"width", "Tvwidth"},
		{"height", "Tvheight"},
		{"squish", "Squish"},
		{"squeezeBottom", "Squeezebottom"},
		// Miscellaneous settings
		{"shrinkpulseProbability", "Shrinkprob"},
		{"useFlutterHorizontalDesync", "Flutter"},
		{"horizontalDesync", "Hdesync"},
		{"channelChangeCycles", "Chcycles"},
		{"lineSharpness", "Linesharpness"},
		{"useLanczos4", "Uselanczos4"},
		{"useRampForMaskIntensity", "Userampformaskintensity"}
	};

	for (const auto& [key, name] : commonParams)
		addPropertyParam(manager, knobs.properties, key, name, page);


	// Pulses: switch channel (one-frame event) and restart the turn-on effect
	OP_NumericParameter switchPulse;
	switchPulse.name = "Switch";
	switchPulse.label = "Switch Channel";
	switchPulse.page = page;
	manager->appendPulse(switchPulse);

	OP_NumericParameter turnOnPulse;
	turnOnPulse.name = "Turnon";
	turnOnPulse.label = "Turn On";
	turnOnPulse.page = page;
	manager->appendPulse(turnOnPulse);

	// Per-channel noise, taken from the channel settings properties
	const atv::ChanSetting channelSetting;
	for (int channel = 0; channel < 2; ++channel)
	{
		addPropertyParam(manager, channelSetting.properties, "noise_level", kNoiseParam[channel], page, kNoiseLabel[channel]);
	}

	// Per-input reception settings, taken from the reception properties
	const atv::AnalogReception reception;
	// Per-source settings are the same for all sources, taken from the base atv::Source properties
	const atv::BarsSource source;
	const std::pair<const char*, const char*> receptionParams[] = {
		{"level", "level"},
		{"multipath", "multipath"},
		{"ofs", "ofs"},
		{"freqerr", "freqerr"},
		{"hfloss_enable", "hfloss"},
	};
	const std::pair<const char*, const char*> sourceParams[] = {
		{"do_ssavi", "dossavi"},
		{"do_cb", "docb"},
		{"filter_enabled", "filterenabled"},
		{"vertical_smoothing", "verticalsmoothing"},
		{"displayTimestamp", "displaytimestamp"},
		{"vertUnderscan", "vertunderscan"},
		{"horizUnderscan", "horizunderscan"},
		{"lineOverscan", "lineoverscan"},
	};
	for (int index = 0; index < kNumInputs; ++index)
	{
		const char* ipage = kInputPage[index];
		for (const auto& [key, suffix] : receptionParams)
			addPropertyParam(manager, reception.properties, key, inputParam(index, suffix), ipage);

		// Per-source settings, taken from the source properties
		for (const auto& [key, suffix] : sourceParams)
			addPropertyParam(manager, source.properties, key, inputParam(index, suffix), ipage);
	}
}

void
AnalogTVTOP::pulsePressed(const char* name, void* /* reserved1 */)
{
	if (strcmp(name, "Switch") == 0)
	{
		mySwitchPending = true;
	}
	else if (strcmp(name, "Turnon") == 0)
	{
		myTurnOnPending = true;
	}
}
