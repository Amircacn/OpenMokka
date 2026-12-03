#ifndef AutoGaitCycleTool_h
#define AutoGaitCycleTool_h

#include "../AbstractTool.h"

#include <QDialog>
#include "Biomech/GaitAnalysis.h"

class QTableWidget;
class Acquisition;

class AutoGaitCycleTool : public AbstractTool
{
public:
  static void RegisterTool(ToolsManager* manager);

  AutoGaitCycleTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class SpatiotemporalTool : public AbstractTool
{
public:
  static void RegisterTool(ToolsManager* manager);

  SpatiotemporalTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class SpatiotemporalDialog : public QDialog
{
  Q_OBJECT

public:
  SpatiotemporalDialog(const mokka::biomech::SpatiotemporalSummary& summary,
                     const QString& subtitle,
                     QWidget* parent = 0);

private slots:
  void onExportCsv();

private:
  mokka::biomech::SpatiotemporalSummary m_Summary;
  QTableWidget* mp_Table;
};

#endif // AutoGaitCycleTool_h
