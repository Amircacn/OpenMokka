#ifndef EnhancedExportTool_h
#define EnhancedExportTool_h

#include "../AbstractTool.h"

class EnhancedExportRegistrar
{
public:
  static void RegisterTools(ToolsManager* manager);
};

class ExportCycleNormalizedTool : public AbstractTool
{
public:
  ExportCycleNormalizedTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class BatchPipelineTool : public AbstractTool
{
public:
  BatchPipelineTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

#endif // EnhancedExportTool_h
