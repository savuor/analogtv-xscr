/* Blue Rectangle TOP - draws a moving blue rectangle on RGB input
*
* This plugin demonstrates:
* - Processing an input TOP (texture)
* - Drawing graphics on top of the input
* - Time-dependent animation
*/

#include "TOP_CPlusPlusBase.h"
using namespace TD;

class BlueRectTOP : public TOP_CPlusPlusBase
{
public:
	BlueRectTOP(const OP_NodeInfo *info, TOP_Context* context);
	virtual ~BlueRectTOP();

	virtual void		getGeneralInfo(TOP_GeneralInfo *, const OP_Inputs*, void*) override;

	virtual void		execute(TOP_Output*,
							const OP_Inputs*,
							void* reserved1) override;

	virtual int32_t		getNumInfoCHOPChans(void *reserved1) override;
	virtual void		getInfoCHOPChan(int32_t index,
								OP_InfoCHOPChan *chan, void* reserved1) override;

	virtual void		setupParameters(OP_ParameterManager *manager, void *reserved1) override;

private:
	const OP_NodeInfo*	myNodeInfo;
	TOP_Context*		myContext;
	
	int					myExecuteCount;
	double				myTotalTime;
};
