/*
 * The Biomechanical ToolKit - MokkaPro Extensions
 */

#include "Tools/RemoveAnalogOffset.h"
#include "Tools/FilterAnalog.h"
#include "Tools/RectifyAnalog.h"
#include "Tools/ScaleAnalog.h"
#include "Tools/SmoothAnalog.h"
#include "Tools/GaitEventDetection.h"
#include "Tools/MarkerSetLabelingTool.h"
#include "Tools/GapFillTool.h"
#include "Tools/FilterMarkersTool.h"
#include "Tools/AutoGaitCycleTool.h"
#include "Tools/EmgForceTools.h"
#include "Tools/EnhancedExportTool.h"

void ToolsManager::init()
{
  // ACQUISITION
  EnhancedExportRegistrar::RegisterTools(this);

  // POINT / MARKER
  MarkerSetLabelingTool::RegisterTool(this);
  GapFillTool::RegisterTool(this);
  FilterMarkersTool::RegisterTool(this);

  // ANALOG / EMG / FORCE
  EmgForceToolsRegistrar::RegisterTools(this);
  this->mp_AnalogMenu->addSeparator();
  RemoveAnalogOffset::RegisterTool(this);
  FilterAnalog::RegisterTool(this);
  RectifyAnalog::RegisterTool(this);
  ScaleAnalog::RegisterTool(this);
  SmoothAnalog::RegisterTool(this);

  // EVENT
  AutoGaitCycleTool::RegisterTool(this);
  this->mp_EventMenu->addSeparator();
  GaitEventDetection::RegisterTool(this);
}
