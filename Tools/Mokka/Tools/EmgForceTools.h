#ifndef EmgForceTools_h
#define EmgForceTools_h

#include "../AbstractTool.h"

class EmgForceToolsRegistrar
{
public:
  static void RegisterTools(ToolsManager* manager);
};

class QuickEmgPipelineTool : public AbstractTool
{
public:
  QuickEmgPipelineTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class NotchAnalogTool : public AbstractTool
{
public:
  NotchAnalogTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class FastEmgAnalysisTool : public AbstractTool
{
public:
  FastEmgAnalysisTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class ForceBalanceReportTool : public AbstractTool
{
public:
  ForceBalanceReportTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

#endif // EmgForceTools_h
