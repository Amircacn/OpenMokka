#ifndef MarkerSetDockWidget_h
#define MarkerSetDockWidget_h

#include <QDockWidget>
#include <QList>

#include "Biomech/MarkerSet.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QUndoCommand;
class Acquisition;
class Model;
class TimeEventControlerWidget;

class MarkerSetDockWidget : public QDockWidget
{
  Q_OBJECT

public:
  MarkerSetDockWidget(QWidget* parent = 0);

  void setAcquisition(Acquisition* acq);
  void setModel(Model* model);
  void setTimeEventControler(TimeEventControlerWidget* tec);

  const mokka::biomech::MarkerSetDefinition& currentMarkerSet() const { return this->m_MarkerSet; }

public slots:
  void refreshAll();
  void setSelectedAcquisitionMarkers(const QList<int>& ids);
  void onMarkerPickedIn3D(int pointId);

signals:
  void pushAcquisitionUndoCommand(QUndoCommand* cmd);
  void pushVisualUndoCommand(QUndoCommand* cmd);
  void focusMarkerRequested(const QList<int>& ids);
  void saveCleanC3dRequested();

private slots:
  void onPresetChanged(int index);
  void onNewMarkerSet();
  void onLoadMarkerSet();
  void onSaveMarkerSet();
  void onCaptureFromC3D();
  void onAddMarkerNames();
  void onRemoveExpectedMarker();
  void onAssignSelected();
  void onApplyColorsAndSegments();
  void onLinkSelectedMarkers();
  void onSwapTwoMarkers();
  void onStitchTwoMarkers();
  void onToggleVirtual();
  void onAutoMatchUnlabeled();
  void onC3dRowDoubleClicked(int row, int col);

private:
  void buildUi();
  void refreshExpectedTable();
  void refreshC3dTable();
  static int findMarkerIdByName(Acquisition* acq, const QString& name);
  QList<int> selectedC3dMarkerIds() const;
  bool assignExpectedRowToMarkerId(int expectedRow, int acqPointId);

  Acquisition* mp_Acquisition;
  Model* mp_Model;
  TimeEventControlerWidget* mp_TimeControler;
  mokka::biomech::MarkerSetDefinition m_MarkerSet;
  QList<int> m_SelectedC3dIds;

  QComboBox* mp_PresetCombo;
  QLabel* mp_SetTitleLabel;
  QLineEdit* mp_AddMarkersEdit;
  QComboBox* mp_SideColorCombo;
  QCheckBox* mp_QuickIdCheck;
  QTableWidget* mp_ExpectedTable;
  QTableWidget* mp_C3dTable;
  QSpinBox* mp_SwapStartSpin;
  QSpinBox* mp_SwapEndSpin;
};

#endif // MarkerSetDockWidget_h
