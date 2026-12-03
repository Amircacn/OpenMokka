#ifndef GaitEventDetection_h
#define GaitEventDetection_h

#include "../AbstractTool.h"

class GaitEventDetection : public AbstractTool
{
public:
  static void RegisterTool(ToolsManager* manager);

  GaitEventDetection(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);

private:
  enum
  {
    ClassicBTKVerticalGRF = 0,
    MultiCycleForcePlate = 1,
    KinematicZeniExcursion = 2,
    KinematicOConnorVelocity = 3
  };
  enum { ManualMapping = 0 };
};

#endif // GaitEventDetection_h
