/* Blue Rectangle TOP - draws a moving blue rectangle on RGB input */

#include "BlueRectTOP.h"

#include <opencv2/core.hpp>

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// Length of the TV turn-on effect in seconds
static const double kTurnOnDuration = 5.0;

// Length of the white flash on channel switch, in state frames (about 0.1 s at 60 fps)
static const int kFlashFrames = 6;

// Rotation step of the red state rectangle, in radians per execute call (about 3 degrees)
static const double kStateRotationStep = 3.0 * M_PI / 180.0;

static const float kBlue[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
static const float kRed[4] = { 1.0f, 0.0f, 0.0f, 1.0f };

// Fills a rectangle of the given size, centred at (centerX, centerY) and rotated by angleRadians
static void fillRotatedRect(float* outMem, int width, int height,
	double centerX, double centerY, double rectWidth, double rectHeight,
	double angleRadians, const float color[4])
{
	double cosRot = cos(angleRadians);
	double sinRot = sin(angleRadians);
	double halfWidth = rectWidth / 2.0;
	double halfHeight = rectHeight / 2.0;

	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			double px = x - centerX;
			double py = y - centerY;
			double rotX = px * cosRot + py * sinRot;
			double rotY = -px * sinRot + py * cosRot;

			if (rotX >= -halfWidth && rotX < halfWidth &&
				rotY >= -halfHeight && rotY < halfHeight)
			{
				int idx = 4 * (y * width + x);
				outMem[idx + 0] = color[0];
				outMem[idx + 1] = color[1];
				outMem[idx + 2] = color[2];
				outMem[idx + 3] = color[3];
			}
		}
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

	info->customOPInfo.opType->setString("Bluerect");
	info->customOPInfo.opLabel->setString("Blue Rectangle");
	info->customOPInfo.opIcon->setString("BLR");

	info->customOPInfo.authorName->setString("Rostislav Vasilikhin");
	info->customOPInfo.authorEmail->setString("savuor@gmail.com");

	// Up to four inputs; the two drop-downs pick which of them are blended
	info->customOPInfo.minInputs = 1;
	info->customOPInfo.maxInputs = 4;

	info->customOPInfo.opHelpURL->setString("https://github.com/savuor/analogtv-xscr");
}

DLLEXPORT
TOP_CPlusPlusBase*
CreateTOPInstance(const OP_NodeInfo* info, TOP_Context* context)
{
	return new BlueRectTOP(info, context);
}

DLLEXPORT
void
DestroyTOPInstance(TOP_CPlusPlusBase* instance, TOP_Context * /* context */)
{
	delete (BlueRectTOP*)instance;
}

};

BlueRectTOP::BlueRectTOP(const OP_NodeInfo* info, TOP_Context* context) :
	myNodeInfo(info),
	myContext(context),
	myExecuteCount(0),
	myTimelineTime(0.0),
	myActiveChannel(0),
	myFlashing(false),
	myFlashUntilFrame(0),
	myTurnOnTime(-kTurnOnDuration)
{
	// Temporary check that OpenCV is linked: print its version to stdout
	printf("OpenCV version: %s\n", cv::getVersionString().c_str());
}

BlueRectTOP::~BlueRectTOP()
{
}

void
BlueRectTOP::getGeneralInfo(TOP_GeneralInfo* ginfo, const OP_Inputs* /* inputs */, void* /* reserved1 */)
{
	ginfo->cookEveryFrameIfAsked = true;
}

void
BlueRectTOP::execute(TOP_Output* output, const OP_Inputs* inputs, void* /* reserved1 */)
{
	myExecuteCount++;

	// Output size comes from the node's Common page resolution; 512x512 is only a fallback
	OP_TextureDesc sizeDesc;
	output->getSuggestedOutputDesc(&sizeDesc, nullptr);
	const int width = sizeDesc.width > 0 ? (int)sizeDesc.width : 512;
	const int height = sizeDesc.height > 0 ? (int)sizeDesc.height : 512;

	// Timeline time: pauses with the timeline and moves back when the user rewinds
	const OP_TimeInfo* timeInfo = inputs->getTimeInfo();
	if (timeInfo && timeInfo->rate > 0.0)
	{
		myTimelineTime = timeInfo->frame / timeInfo->rate;
	}

	// A switch shows white for 0.1 s, then the other channel is displayed
	bool showWhite = myFlashing && myExecuteCount < myFlashUntilFrame;
	if (myFlashing && !showWhite)
	{
		myFlashing = false;
		myActiveChannel = 1 - myActiveChannel;
	}

	OP_TOPInputDownloadOptions opts;
	opts.pixelFormat = OP_PixelFormat::RGBA32Float;

	// Channel 1 uses Input1/Input2/Blend, channel 2 uses Ch2input1/Ch2input2/Ch2blend
	const char* input1Param = (myActiveChannel == 0) ? "Input1" : "Ch2input1";
	const char* input2Param = (myActiveChannel == 0) ? "Input2" : "Ch2input2";
	const char* blendParam = (myActiveChannel == 0) ? "Blend" : "Ch2blend";

	// The drop-downs hold the index (0-3) of the input used in each blend slot
	int index1 = atoi(inputs->getParString(input1Param));
	int index2 = atoi(inputs->getParString(input2Param));
	index1 = (index1 < 0 || index1 > 3) ? 0 : index1;
	index2 = (index2 < 0 || index2 > 3) ? 0 : index2;

	// Download the selected inputs (an unconnected input counts as black)
	auto downloadInput = [inputs, &opts](int index) {
		OP_SmartRef<OP_TOPDownloadResult> result;
		if (index < inputs->getNumInputs())
		{
			const OP_TOPInput* input = inputs->getInputTOP(index);
			if (input)
			{
				result = input->downloadTexture(opts, nullptr);
			}
		}
		return result;
	};
	OP_SmartRef<OP_TOPDownloadResult> res1 = downloadInput(index1);
	OP_SmartRef<OP_TOPDownloadResult> res2 = downloadInput(index2);

	// Each input is tiled (repeated) across the output at its own size
	uint64_t pixelCount = uint64_t(width) * height * 4;
	uint64_t bufferSize = pixelCount * sizeof(float);
	OP_SmartRef<TOP_Buffer> buf = myContext->createOutputBuffer(bufferSize, TOP_BufferFlags::None, nullptr);
	float* outMem = (float*)buf->data;

	// During the switch flash the output is plain white
	if (showWhite)
	{
		for (uint64_t i = 0; i < pixelCount; ++i)
		{
			outMem[i] = 1.0f;
		}
		TOP_UploadInfo whiteInfo;
		whiteInfo.textureDesc.width = width;
		whiteInfo.textureDesc.height = height;
		whiteInfo.textureDesc.texDim = OP_TexDim::e2D;
		whiteInfo.textureDesc.pixelFormat = OP_PixelFormat::RGBA32Float;
		output->uploadBuffer(&buf, whiteInfo, nullptr);
		return;
	}

	// Blend: out = in1 * (1 - blend) + in2 * blend
	// An input that is missing or unreadable counts as black
	struct TileSource
	{
		const float* data;
		int width;
		int height;
	};
	auto makeSource = [](const OP_SmartRef<OP_TOPDownloadResult>& r) {
		TileSource s = { nullptr, 0, 0 };
		if (r && r->getData() && r->textureDesc.width > 0 && r->textureDesc.height > 0)
		{
			uint64_t expectedSize = uint64_t(r->textureDesc.width) * r->textureDesc.height * 4 * sizeof(float);
			if (r->size >= expectedSize)
			{
				s.data = (const float*)r->getData();
				s.width = r->textureDesc.width;
				s.height = r->textureDesc.height;
			}
		}
		return s;
	};
	TileSource src1 = makeSource(res1);
	TileSource src2 = makeSource(res2);

	// Pixel of a source at output position (x, y), wrapping around the input's size
	auto pixelOf = [](const TileSource& s, int x, int y) -> const float* {
		return s.data ? s.data + 4 * ((y % s.height) * s.width + (x % s.width)) : nullptr;
	};

	float blend2 = (float)inputs->getParDouble(blendParam);
	float blend1 = 1.0f - blend2;
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			const float* p1 = pixelOf(src1, x, y);
			const float* p2 = pixelOf(src2, x, y);
			float* out = outMem + 4 * (y * width + x);
			for (int c = 0; c < 4; ++c)
			{
				out[c] = (p1 ? p1[c] * blend1 : 0.0f) + (p2 ? p2[c] * blend2 : 0.0f);
			}
		}
	}

	// Blue rectangle: moves on timeline time, rotation comes from the Rotation parameter
	const double rectWidth = 32.0;
	const double rectHeight = 32.0;
	const double cycleTime = 5.0;

	// Get Y height parameter
	double yHeightNorm = inputs->getParDouble("Yheight");
	int rectY = (int)(yHeightNorm * (height - rectHeight));

	// Calculate horizontal position
	double cycleProgress = fmod(myTimelineTime, cycleTime);
	int rectX = (int)(cycleProgress / cycleTime * (width - rectWidth));

	// Get rotation parameter
	double rotationNorm = inputs->getParDouble("Rotation");
	double rotationRadians = rotationNorm * 2.0 * M_PI;
	fillRotatedRect(outMem, width, height, rectX + rectWidth / 2.0, rectY + rectHeight / 2.0,
		rectWidth, rectHeight, rotationRadians, kBlue);

	// Red rectangle: rotates by a fixed angle per execute call, so it follows the state, not the timeline
	const double stateAngle = myExecuteCount * kStateRotationStep;
	fillRotatedRect(outMem, width, height, width * 0.25, height * 0.5,
		rectWidth, rectHeight, stateAngle, kRed);

	// Turn-on effect: brightness rises from 0 to full while a radial vignette shrinks to nothing
	double turnOnElapsed = myTimelineTime - myTurnOnTime;
	if (turnOnElapsed < kTurnOnDuration)
	{
		float brightness = (float)(turnOnElapsed / kTurnOnDuration);
		float vignette = 1.0f - brightness;
		double screenCenterX = (width - 1) / 2.0;
		double screenCenterY = (height - 1) / 2.0;
		// Squared distance from the centre, normalised so the corners are 1
		double maxDist2 = std::max(screenCenterX * screenCenterX + screenCenterY * screenCenterY, 1.0);
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				double dx = x - screenCenterX;
				double dy = y - screenCenterY;
				float r2 = (float)((dx * dx + dy * dy) / maxDist2);
				float factor = brightness * (1.0f - vignette * r2);
				float* out = outMem + 4 * (y * width + x);
				out[0] *= factor;
				out[1] *= factor;
				out[2] *= factor;
			}
		}
	}

	// Upload result
	TOP_UploadInfo uploadInfo;
	uploadInfo.textureDesc.width = width;
	uploadInfo.textureDesc.height = height;
	uploadInfo.textureDesc.texDim = OP_TexDim::e2D;
	uploadInfo.textureDesc.pixelFormat = OP_PixelFormat::RGBA32Float;

	output->uploadBuffer(&buf, uploadInfo, nullptr);
}

int32_t
BlueRectTOP::getNumInfoCHOPChans(void * /* reserved1 */)
{
	return 2;
}

void
BlueRectTOP::getInfoCHOPChan(int32_t index, OP_InfoCHOPChan* chan, void* /* reserved1 */)
{
	if (index == 0)
	{
		chan->name->setString("executeCount");
		chan->value = (float)myExecuteCount;
	}
	else if (index == 1)
	{
		chan->name->setString("totalTime");
		chan->value = (float)myTimelineTime;
	}
}

void
BlueRectTOP::setupParameters(OP_ParameterManager *manager, void * /* reserved1 */)
{
	// Y position parameter (0 to 1, as a fraction of height)
	OP_NumericParameter yheight;
	yheight.name = "Yheight";
	yheight.label = "Y Height";
	yheight.defaultValues[0] = 0.0;
	yheight.minSliders[0] = 0.0f;
	yheight.maxSliders[0] = 1.0f;
	yheight.minValues[0] = 0.0f;
	yheight.maxValues[0] = 1.0f;
	yheight.clampMins[0] = true;
	yheight.clampMaxes[0] = true;
	manager->appendFloat(yheight);

	// Rotation parameter (0 to 1, wrapping like a dial for 0-360 degrees)
	OP_NumericParameter rotation;
	rotation.name = "Rotation";
	rotation.label = "Rotation";
	rotation.defaultValues[0] = 0.0;
	rotation.minSliders[0] = 0.0f;
	rotation.maxSliders[0] = 1.0f;
	rotation.minValues[0] = 0.0f;
	rotation.maxValues[0] = 1.0f;
	rotation.clampMins[0] = false;
	rotation.clampMaxes[0] = false;
	manager->appendFloat(rotation);

	// Input selectors for the two blend slots (index of the input, 0 to 3)
	const char* inputNames[] = { "0", "1", "2", "3" };
	const char* inputLabels[] = { "Input 0", "Input 1", "Input 2", "Input 3" };

	OP_StringParameter in1;
	in1.name = "Input1";
	in1.label = "Input 1";
	in1.page = "Channel 1";
	in1.defaultValue = "0";
	manager->appendMenu(in1, 4, inputNames, inputLabels);

	OP_StringParameter in2;
	in2.name = "Input2";
	in2.label = "Input 2";
	in2.page = "Channel 1";
	in2.defaultValue = "1";
	manager->appendMenu(in2, 4, inputNames, inputLabels);

	// Blend between input 1 and input 2 (0 = all input 1, 1 = all input 2)
	OP_NumericParameter blend;
	blend.name = "Blend";
	blend.label = "Blend";
	blend.page = "Channel 1";
	blend.defaultValues[0] = 0.0;
	blend.minSliders[0] = 0.0f;
	blend.maxSliders[0] = 1.0f;
	blend.minValues[0] = 0.0f;
	blend.maxValues[0] = 1.0f;
	blend.clampMins[0] = true;
	blend.clampMaxes[0] = true;
	manager->appendFloat(blend);

	// Channel 2 (not displayed yet; its parameters are only created here)
	OP_StringParameter ch2In1;
	ch2In1.name = "Ch2input1";
	ch2In1.label = "Input 1";
	ch2In1.page = "Channel 2";
	ch2In1.defaultValue = "0";
	manager->appendMenu(ch2In1, 4, inputNames, inputLabels);

	OP_StringParameter ch2In2;
	ch2In2.name = "Ch2input2";
	ch2In2.label = "Input 2";
	ch2In2.page = "Channel 2";
	ch2In2.defaultValue = "1";
	manager->appendMenu(ch2In2, 4, inputNames, inputLabels);

	OP_NumericParameter ch2Blend;
	ch2Blend.name = "Ch2blend";
	ch2Blend.label = "Blend";
	ch2Blend.page = "Channel 2";
	ch2Blend.defaultValues[0] = 0.0;
	ch2Blend.minSliders[0] = 0.0f;
	ch2Blend.maxSliders[0] = 1.0f;
	ch2Blend.minValues[0] = 0.0f;
	ch2Blend.maxValues[0] = 1.0f;
	ch2Blend.clampMins[0] = true;
	ch2Blend.clampMaxes[0] = true;
	manager->appendFloat(ch2Blend);

	// Pulse that starts a channel switch
	OP_NumericParameter switchPulse;
	switchPulse.name = "Switch";
	switchPulse.label = "Switch Channel";
	manager->appendPulse(switchPulse);

	// Pulse that restarts the TV turn-on effect
	OP_NumericParameter turnOnPulse;
	turnOnPulse.name = "Turnon";
	turnOnPulse.label = "Turn On";
	manager->appendPulse(turnOnPulse);
}

void
BlueRectTOP::pulsePressed(const char* name, void* /* reserved1 */)
{
	if (strcmp(name, "Switch") == 0)
	{
		myFlashing = true;
		myFlashUntilFrame = myExecuteCount + kFlashFrames;
	}
	else if (strcmp(name, "Turnon") == 0)
	{
		myTurnOnTime = myTimelineTime;
	}
}
