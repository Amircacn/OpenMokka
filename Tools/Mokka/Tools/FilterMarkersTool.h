#ifndef FilterMarkersTool_h
#define FilterMarkersTool_h

#include "../AbstractTool.h"

#include <QDialog>
#include <QList>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QListWidget;
class QSpinBox;
class Acquisition;

class FilterMarkersTool : public AbstractTool
{
public:
  static void RegisterTool(ToolsManager* manager);

  FilterMarkersTool(QWidget* parent = 0);
  virtual RunState run(ToolCommands* cmds, ToolsData* const data);
};

class FilterMarkersDialog : public QDialog
{
  Q_OBJECT

public:
  FilterMarkersDialog(Acquisition* acq, const QList<int>& preselected, QWidget* parent = 0);

  QList<int> selectedMarkerIds() const;
  bool useDespike() const;
  int despikeWindow() const;
  double despikeSigma() const;
  bool useButterworth() const;
  double butterworthCutoff() const;
  int butterworthOrder() const;
  bool useSavGol() const;
  int savGolWindow() const;

private slots:
  void selectAll();
  void selectNone();

private:
  QListWidget* mp_MarkerList;
  QCheckBox* mp_DespikeCheck;
  QSpinBox* mp_DespikeWinSpin;
  QDoubleSpinBox* mp_DespikeSigmaSpin;
  QCheckBox* mp_ButterCheck;
  QDoubleSpinBox* mp_ButterCutoffSpin;
  QComboBox* mp_ButterOrderCombo;
  QCheckBox* mp_SavGolCheck;
  QSpinBox* mp_SavGolWinSpin;
};

#endif // FilterMarkersTool_h
