/* Analog TV TOP - TouchDesigner wrapper around the analogtv engine from src/
*
* Two channels, each with up to two receptions (inputs 0-1 for channel 1, inputs 2-3 for channel 2).
* Channels are switched by a pulse, which is a one-frame event for the analog TV state.
*/

#include "TOP_CPlusPlusBase.h"

// Engine headers (src/); ImageSource is included directly so the plugin can write frames into it
#include "source_types.hpp"
#include "analogtv.hpp"

#include <atomic>
#include <memory>
#include <vector>

using namespace TD;

class AnalogTVTOP : public TOP_CPlusPlusBase
{
public:
	AnalogTVTOP(const OP_NodeInfo *info, TOP_Context* context);
	virtual ~AnalogTVTOP();

	virtual void		getGeneralInfo(TOP_GeneralInfo *, const OP_Inputs*, void*) override;

	virtual void		execute(TOP_Output*,
							const OP_Inputs*,
							void* reserved1) override;

	virtual void		setupParameters(OP_ParameterManager *manager, void *reserved1) override;

	virtual void		pulsePressed(const char* name, void* reserved1) override;

private:
	// Receptions and their sources of one channel; receptions[i] reads TD input connected[i]
	struct ChannelState
	{
		bool built = false;
		// TD inputs of this channel that are connected when the channel was built
		std::vector<int> connected;
		// Input{N} parameter set used by each reception (the placeholder uses the channel's first input)
		std::vector<int> paramIndex;
		std::vector<atv::AnalogReception> receptions;
		// Last Input{N}ofs value written to each reception; ofs drifts in the engine by freqerr each frame
		std::vector<double> appliedOfs;
		std::vector<std::unique_ptr<atv::ImageSource>> sources;
	};

	void			updateChannelLayout(int channel, const OP_Inputs* inputs);

	// State frame: counts execute calls, never goes back; drives the analog TV state
	int					myStateFrame;
	// Timeline time in seconds (frame / rate); follows the timeline, including rewinds
	double				myTimelineTime;
	// Timeline time of the last Turnon pulse; the TV turn-on effect is measured from it
	double				myTurnOnTime;

	// Pulses are set from pulsePressed and consumed by execute
	std::atomic<bool>	mySwitchPending;
	std::atomic<bool>	myTurnOnPending;

	TOP_Context*		myContext;
	int					myActiveChannel;
	ChannelState		myChannels[2];

	// Output size the analog TV object was built for; the object is rebuilt when it changes
	int					myOutWidth;
	int					myOutHeight;
	std::unique_ptr<atv::SetTopBox>	myTV;
	cv::RNG				myRng;
};
