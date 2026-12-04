#ifndef GapRangeDockWidget_h
#define GapRangeDockWidget_h

#include <QDockWidget>
#include <QList>
#include <vector>

#include "Biomech/GapFilling.h"
#include "btkPoint.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QUndoCommand;
class QUndoStack;
class Acquisition;
class Model;
class TimeEventControlerWidget;

class GapRangeDockWidget : public QDockWidget
{
  Q_OBJECT

public:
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

  GapRangeDockWidget(QWidget* parent = 0);

  void setAcquisition(Acquisition* acq);
  void setModel(Model* model);
  void setTimeEventControler(TimeEventControlerWidget* tec);
  void setUndoStack(QUndoStack* stack);

public slots:
  void refreshAll();
  void setSelectedMarkers(const QList<int>& ids);
  void selectSingleMarker(int id);
  void seekNextGap();
  void seekNextSpike();
  void setRangeFromCurrentFrameStart();
  void setRangeFromCurrentFrameEnd();
  void syncRangeFromTimeBarRoi();
  void pushRangeToTimeBarRoi();

signals:
  void seekFrameRequested(int frame);
  void focusMarkerRequested(const QList<int>& ids);
  void pushAcquisitionUndoCommand(QUndoCommand* cmd);

private slots:
  void onGapRowActivated();
  void onMethodChanged(int index);
  void onFillSelectedGapOrRange();
  void onAutoFillAll();
  void onCutSelectedRange();
  void onCutOutsideRange();
  void onMakeUnnamedRange();
  void onDespikeRange();
  void onSmoothRange();
  void onCopyRange();
  void onPasteRange();

private:
  void buildUi();
  void refreshMarkerComboAndTargetLabel();
  void refreshGapTable();
  void populateDonors();
  void suggestDonorsForMarker(int pointId);
  QList<int> targetMarkerIds() const;
  std::vector<OwnedDonor> gatherSelectedDonors(int excludePointId) const;
  mokka::biomech::GapFillMethod selectedMethod() const;
  void rangeIndicesZeroBased(int& idx1, int& idx2) const;

  Acquisition* mp_Acquisition;
  Model* mp_Model;
  TimeEventControlerWidget* mp_TimeControler;
  QUndoStack* mp_UndoStack;

  QList<int> m_SelectedMarkerIds;
  QList<GapRowInfo> m_Gaps;

  // Clipboard for Copy / Paste frame range
  bool m_HasClipboard;
  btk::Point::Values m_ClipboardValues;
  btk::Point::Residuals m_ClipboardResiduals;

  // UI controls
  QLabel* mp_TargetLabel;
  QComboBox* mp_ScopeCombo; // 0 = Selected markers, 1 = All markers
  QSpinBox* mp_StartSpin;
  QSpinBox* mp_EndSpin;
  QDoubleSpinBox* mp_SmoothCutoffSpin;

  QCheckBox* mp_FilterByMarkerCheck;
  QLabel* mp_GapSummaryLabel;
  QTableWidget* mp_GapTable;

  QComboBox* mp_MethodCombo;
  QSpinBox* mp_MaxLenSpin;
  QListWidget* mp_DonorList;
  QPushButton* mp_UndoBtn;
  QPushButton* mp_RedoBtn;
};

#endif // GapRangeDockWidget_h
