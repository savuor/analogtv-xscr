/* Blue Rectangle TOP - draws a moving blue rectangle on RGB input */

#include "BlueRectTOP.h"

#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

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

	// Download the input texture - request RGBA32Float format for consistent processing
	OP_TOPInputDownloadOptions opts;
	opts.pixelFormat = OP_PixelFormat::RGBA32Float;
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
	
	// Get Y height parameter (0 to 1, as fraction of image height)
	double yHeightNorm = inputs->getParDouble("Yheight");
	int rectY = (int)(yHeightNorm * (height - rectHeight));
	
	// Calculate position: moves right, cycles every 5 seconds
	double cycleProgress = fmod(myTotalTime, cycleTime);  // 0 to cycleTime
	int rectX = (int)(cycleProgress / cycleTime * (width - rectWidth));

	// Create output buffer (always RGBA32Float)
	uint64_t bufferSize = uint64_t(width) * height * 4 * sizeof(float);
	OP_SmartRef<TOP_Buffer> buf = myContext->createOutputBuffer(bufferSize, TOP_BufferFlags::None, nullptr);

	float* outMem = (float*)buf->data;

	// Copy input data - since we requested RGBA32Float, input is already in that format
	const float* inMem = (const float*)inputData;
	memcpy(outMem, inMem, bufferSize);

	// Get rotation parameter (0 to 1, representing 0 to 360 degrees)
	double rotationNorm = inputs->getParDouble("Rotation");
	double rotationDegrees = rotationNorm * 360.0;
	double rotationRadians = rotationDegrees * M_PI / 180.0;
	double cosRot = cos(rotationRadians);
	double sinRot = sin(rotationRadians);

	// Rectangle center
	double centerX = rectX + rectWidth / 2.0;
	double centerY = rectY + rectHeight / 2.0;
	double halfWidth = rectWidth / 2.0;
	double halfHeight = rectHeight / 2.0;

	// Draw blue rectangle with rotation
	for (int y = 0; y < height; ++y)
	{
		for (int x = 0; x < width; ++x)
		{
			// Translate pixel to rectangle center
			double px = x - centerX;
			double py = y - centerY;

			// Rotate pixel coordinates back (inverse rotation)
			double rotX = px * cosRot + py * sinRot;
			double rotY = -px * sinRot + py * cosRot;

			// Check if rotated pixel is inside rectangle bounds
			if (rotX >= -halfWidth && rotX < halfWidth &&
				rotY >= -halfHeight && rotY < halfHeight)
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
	rotation.clampMins[0] = false;  // Don't clamp - allow wrapping past 1.0
	rotation.clampMaxes[0] = false; // Don't clamp - allow wrapping past 1.0
	manager->appendFloat(rotation);
}
