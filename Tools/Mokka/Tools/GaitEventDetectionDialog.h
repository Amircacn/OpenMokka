#ifndef GaitEventDetectionDialog_h
#define GaitEventDetectionDialog_h

#include "ui_GaitEventDetectionDialog.h"

#include <QDialog>

class Acquisition;
class QComboBox;
class QDoubleSpinBox;
class QSpinBox;

class GaitEventDetectionDialog : public QDialog, public Ui::GaitEventDetectionDialog
{
  Q_OBJECT

public:
  GaitEventDetectionDialog(QWidget* parent = 0);
  void initialize(const Acquisition* const acq);

  // Extended Multi-Cycle Force Plate options
  QSpinBox* fpHysteresisSpinBox;
  QSpinBox* fpMinContactMsSpinBox;
  QComboBox* fpUpAxisComboBox;

  // Extended Kinematic Marker options (no force plate)
  QDoubleSpinBox* kinCutoffSpinBox;
  QSpinBox* kinMinCycleMsSpinBox;
  QComboBox* kinUpAxisComboBox;
  QComboBox* kinLeftHeelCombo;
  QComboBox* kinLeftToeCombo;
  QComboBox* kinRightHeelCombo;
  QComboBox* kinRightToeCombo;
  QComboBox* kinPelvisCombo;

public slots:
  void setMappingMethod(int index);
  void setDetectionMethod(int index);
  void toggleDetectionOptions();

private slots:
  void checkManualMapping();

private:
  void setupExtendedControls();
  void populateMarkerCombos(const Acquisition* const acq);
};

#endif // GaitEventDetectionDialog_h
