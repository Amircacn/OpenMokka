#ifndef GapFillTool_h
#define GapFillTool_h

#include "../AbstractTool.h"

#include <QDialog>
#include <QList>
#include <vector>

#include "Biomech/GapFilling.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QSpinBox;
class QTableWidget;
class Acquisition;
class Model;

class GapFillTool : public AbstractTool
{
public:
  static void RegisterTool(ToolsManager* manager);

  GapFillTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class GapFillDialog : public QDialog
{
  Q_OBJECT

public:
  GapFillDialog(Acquisition* acq, Model* model, ToolCommands* cmds, QWidget* parent = 0);
  bool hasAppliedChanges() const { return this->m_Changed; }

private slots:
  void refreshGaps();
  void onMethodChanged(int index);
  void onGapSelectionChanged();
  void onFillSelected();
  void onAutoFillAll();

private:
  struct GapRowInfo
  {
    int pointId;
    QString label;
    mokka::biomech::MarkerGap gap;
  };
  struct OwnedDonor
  {
    mokka::biomech::TrajectoryMatrix coords;
    mokka::biomech::ResidualVector res;
  };

  Acquisition* mp_Acquisition;
  Model* mp_Model;
  ToolCommands* mp_Cmds;
  bool m_Changed;
  QList<GapRowInfo> m_Gaps;

  QTableWidget* mp_GapTable;
  QLabel* mp_StatsLabel;
  QComboBox* mp_MethodCombo;
  QSpinBox* mp_MaxLenSpin;
  QListWidget* mp_DonorList;
  QLabel* mp_DonorHintLabel;

  mokka::biomech::GapFillMethod selectedMethod() const;
  std::vector<OwnedDonor> gatherSelectedDonors(int excludePointId) const;
  void suggestDonorsForMarker(int pointId);
};

#endif // GapFillTool_h
