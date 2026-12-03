#ifndef MarkerSetLabelingTool_h
#define MarkerSetLabelingTool_h

#include "../AbstractTool.h"

#include <QDialog>
#include <QList>
#include <QString>

#include "Biomech/MarkerSet.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QSpinBox;
class QTableWidget;
class Acquisition;
class Model;

class MarkerSetLabelingTool : public AbstractTool
{
public:
  static void RegisterTool(ToolsManager* manager);

  MarkerSetLabelingTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class MarkerSetLabelingDialog : public QDialog
{
  Q_OBJECT

public:
  MarkerSetLabelingDialog(Acquisition* acq, Model* model, ToolCommands* cmds, QWidget* parent = 0);
  bool hasAppliedChanges() const { return this->m_Changed; }

private slots:
  void onPresetChanged(int index);
  void onLoadMarkerSetFile();
  void onSaveMarkerSetFile();
  void onCreateFromAcquisition();
  void onApplyMarkerSetColorsAndSegments();
  void onAssignSelectedLabel();
  void onSwapTwoMarkers();
  void onStitchTwoMarkers();
  void onToggleVirtualMarker();
  void onAutoMatchUnlabeled();
  void refreshMarkerTable();
  void refreshExpectedList();

private:
  Acquisition* mp_Acquisition;
  Model* mp_Model;
  ToolCommands* mp_Cmds;
  mokka::biomech::MarkerSetDefinition m_MarkerSet;
  bool m_Changed;

  QComboBox* mp_PresetCombo;
  QLabel* mp_SetInfoLabel;
  QCheckBox* mp_ApplyColorsCheck;
  QCheckBox* mp_ApplyVirtualCheck;
  QCheckBox* mp_CreateSegmentsCheck;

  QTableWidget* mp_MarkerTable;
  QTableWidget* mp_ExpectedTable;
  QSpinBox* mp_SwapStartSpin;
  QSpinBox* mp_SwapEndSpin;
  QComboBox* mp_AssignLabelCombo;

  QList<int> selectedAcquisitionMarkerIds() const;
  static int findMarkerIdByName(Acquisition* acq, const QString& name);
};

#endif // MarkerSetLabelingTool_h
