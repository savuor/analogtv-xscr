/* Blue Rectangle TOP - draws a moving blue rectangle on RGB input */

#include "BlueRectTOP.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <cmath>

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

	info->customOPInfo.authorName->setString("TouchDesigner Community");
	info->customOPInfo.authorEmail->setString("dev@example.com");

	// Requires 1 input
	info->customOPInfo.minInputs = 1;
	info->customOPInfo.maxInputs = 1;

	info->customOPInfo.opHelpURL->setString("https://derivative.ca");
}

DLLEXPORT
TOP_CPlusPlusBase*
CreateTOPInstance(const OP_NodeInfo* info, TOP_Context* context)
{
	return new BlueRectTOP(info, context);
}

DLLEXPORT
void
DestroyTOPInstance(TOP_CPlusPlusBase* instance, TOP_Context *context)
{
	delete (BlueRectTOP*)instance;
}

};

BlueRectTOP::BlueRectTOP(const OP_NodeInfo* info, TOP_Context* context) :
	myNodeInfo(info),
	myContext(context),
	myExecuteCount(0),
	myTotalTime(0.0)
{
}

BlueRectTOP::~BlueRectTOP()
{
}

void
BlueRectTOP::getGeneralInfo(TOP_GeneralInfo* ginfo, const OP_Inputs* inputs, void* reserved1)
{
	ginfo->cookEveryFrameIfAsked = true;
}

void
BlueRectTOP::execute(TOP_Output* output, const OP_Inputs* inputs, void* reserved1)
{
	myExecuteCount++;

	// Get the input TOP
	const OP_TOPInput* inputTOP = inputs->getInputTOP(0);
	if (!inputTOP)
	{
		return;
	}

	// Download the input texture
	OP_TOPInputDownloadOptions opts;
	OP_SmartRef<OP_TOPDownloadResult> downRes = inputTOP->downloadTexture(opts, nullptr);

	if (!downRes)
	{
		return;
	}

	// Get the data (this will stall until download is complete)
	const void* inputData = downRes->getData();
	if (!inputData)
	{
		return;
	}

	// Get texture info
	const OP_TextureDesc& texDesc = downRes->textureDesc;
	int width = texDesc.width;
	int height = texDesc.height;

	// Update time based on frame rate (assume 60fps for now, we'll use actual if available)
	double frameTime = 1.0 / 60.0;  // 60fps default
	myTotalTime += frameTime;

	// Rectangle parameters
	int rectWidth = 32;
	int rectHeight = 32;
	int cycleTime = 5;  // Jump back every 5 seconds
	
	// Calculate position: moves right, cycles every 5 seconds
	double cycleProgress = fmod(myTotalTime, cycleTime);  // 0 to cycleTime
	int rectX = (int)(cycleProgress / cycleTime * (width - rectWidth));
	int rectY = 0;  // Top of the image

	// Create output buffer
	uint64_t bufferSize = uint64_t(width) * height * 4 * sizeof(float);
	OP_SmartRef<TOP_Buffer> buf = myContext->createOutputBuffer(bufferSize, TOP_BufferFlags::None, nullptr);

	float* outMem = (float*)buf->data;

	// Determine if we need to convert from the input format to RGBA32Float
	// Copy input data and draw rectangle on top
	
	if (texDesc.pixelFormat == OP_PixelFormat::RGBA32Float)
	{
		// Direct float copy
		const float* inMem = (const float*)inputData;
		memcpy(outMem, inMem, bufferSize);
	}
	else if (texDesc.pixelFormat == OP_PixelFormat::RGBA8Fixed)
	{
		// Convert from 8-bit to float
		const uint8_t* inByte = (const uint8_t*)inputData;
		for (int y = 0; y < height; ++y)
		{
			for (int x = 0; x < width; ++x)
			{
				int inIdx = 4 * (y * width + x);
				int outIdx = 4 * (y * width + x);
				
				outMem[outIdx + 0] = inByte[inIdx + 0] / 255.0f;  // R
				outMem[outIdx + 1] = inByte[inIdx + 1] / 255.0f;  // G
				outMem[outIdx + 2] = inByte[inIdx + 2] / 255.0f;  // B
				outMem[outIdx + 3] = inByte[inIdx + 3] / 255.0f;  // A
			}
		}
	}
	else
	{
		// For other formats, just try to interpret as float
		memcpy(outMem, inputData, bufferSize);
	}

	// Draw blue rectangle
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			// Check if pixel is inside rectangle
			if (x >= rectX && x < rectX + rectWidth &&
				y >= rectY && y < rectY + rectHeight)
			{
				int idx = 4 * (y * width + x);
				outMem[idx + 0] = 0.0f;  // R = 0
				outMem[idx + 1] = 0.0f;  // G = 0
				outMem[idx + 2] = 1.0f;  // B = 1 (blue)
				outMem[idx + 3] = 1.0f;  // A = 1
			}
		}
	}

	// Upload the processed buffer
	TOP_UploadInfo uploadInfo;
	uploadInfo.textureDesc.width = width;
	uploadInfo.textureDesc.height = height;
	uploadInfo.textureDesc.texDim = OP_TexDim::e2D;
	uploadInfo.textureDesc.pixelFormat = OP_PixelFormat::RGBA32Float;

	output->uploadBuffer(&buf, uploadInfo, nullptr);
}

int32_t
BlueRectTOP::getNumInfoCHOPChans(void *reserved1)
{
	return 2;
}

void
BlueRectTOP::getInfoCHOPChan(int32_t index, OP_InfoCHOPChan* chan, void* reserved1)
{
	if (index == 0)
	{
		chan->name->setString("executeCount");
		chan->value = (float)myExecuteCount;
	}
	else if (index == 1)
	{
		chan->name->setString("totalTime");
		chan->value = (float)myTotalTime;
	}
}

void
BlueRectTOP::setupParameters(OP_ParameterManager *manager, void *reserved1)
{
	// No additional parameters needed for this basic example
}
