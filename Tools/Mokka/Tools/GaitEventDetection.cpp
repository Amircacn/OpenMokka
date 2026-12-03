/*
 * The Biomechanical ToolKit - Upgraded for MokkaPro
 */

#include "GaitEventDetection.h"
#include "GaitEventDetectionDialog.h"
#include "BiomechBridge.h"
#include "../UndoCommands.h"

#include <btkVerticalGroundReactionForceGaitEventDetector.h>

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>

void GaitEventDetection::RegisterTool(ToolsManager* manager)
{
  manager->addEventTool(tr("Gait Event Detection..."), ToolFactory<GaitEventDetection>);
};

GaitEventDetection::GaitEventDetection(QWidget* parent)
: AbstractTool("Gait Event Detection", parent)
{};

AbstractTool::RunState GaitEventDetection::run(ToolCommands* cmds, ToolsData* const data)
{
  GaitEventDetectionDialog dialog(this->parentWidget());
  dialog.initialize(data->acquisition());
  if (dialog.exec() != QDialog::Accepted)
    return Cancel;

  Acquisition* acq = data->acquisition();
  QList<Event*> gaitEvents;
  QList<int> gaitEventIds;
  bool error = true;
  QSettings settings;
  int methodIdx = dialog.detectionMethodComboBox->currentIndex();
  int bounds[2];
  acq->regionOfInterest(bounds[0], bounds[1]);

  try
  {
    if (methodIdx == ClassicBTKVerticalGRF)
    {
      btk::WrenchCollection::Pointer forceplates = btk::WrenchCollection::New();
      std::vector<std::string> mapping(dialog.manualMappingTable->rowCount());
      if (dialog.mappingMethodComboBox->currentIndex() == ManualMapping)
      {
        QList<QVariant> lastManualMapping;
        for (int i = 0; i < dialog.manualMappingTable->rowCount(); ++i)
        {
#ifndef Q_OS_MAC
          QComboBox* cb = static_cast<QComboBox*>(dialog.manualMappingTable->cellWidget(i, 2)->layout()->itemAt(0)->widget());
#else
          QComboBox* cb = static_cast<QComboBox*>(dialog.manualMappingTable->cellWidget(i, 2));
#endif
          lastManualMapping.append(cb->currentIndex());
          if (cb->currentIndex() == 0)
            continue;
          forceplates->InsertItem(acq->btkGroundReactionWrenches()->GetItem(i));
          mapping[i] = cb->currentText().toStdString();
        }
        settings.setValue("Tools/GaitEventDetection/lastManualMapping", lastManualMapping);
      }

      btk::VerticalGroundReactionForceGaitEventDetector::Pointer vgrfged = btk::VerticalGroundReactionForceGaitEventDetector::New();
      vgrfged->SetInput(forceplates);
      vgrfged->SetThresholdValue(dialog.verticalForceThresholdSpinBox->value());
      vgrfged->SetForceplateContextMapping(mapping);
      vgrfged->SetRegionOfInterest(bounds[0] - acq->firstFrame(), bounds[1] - acq->firstFrame());
      vgrfged->SetAcquisitionInformation(acq->firstFrame(), acq->pointFrequency(), "");
      btk::EventCollection::Pointer output = vgrfged->GetOutput();
      output->Update();

      for (btk::EventCollection::ConstIterator it = output->Begin(); it != output->End(); ++it)
      {
        Event* e = new Event();
        e->label = QString::fromStdString((*it)->GetLabel());
        e->description = QString::fromStdString((*it)->GetDescription());
        e->context = QString::fromStdString((*it)->GetContext());
        e->subject = QString::fromStdString((*it)->GetSubject());
        e->time = (*it)->GetTime();
        e->frame = (*it)->GetFrame();
        e->iconId = (*it)->GetId();
        gaitEvents.append(e);
        gaitEventIds.append(acq->generateNewEventId());
      }
      settings.setValue("Tools/GaitEventDetection/verticalForceThresholdValue", dialog.verticalForceThresholdSpinBox->value());
      error = false;
    }
    else if (methodIdx == MultiCycleForcePlate)
    {
      auto plates = mokka::bridge::extractForcePlates(acq);
      if (plates.empty())
        throw std::runtime_error("No force plates found in acquisition.");

      for (int i = 0; i < dialog.manualMappingTable->rowCount() && i < static_cast<int>(plates.size()); ++i)
      {
#ifndef Q_OS_MAC
        QComboBox* cb = static_cast<QComboBox*>(dialog.manualMappingTable->cellWidget(i, 2)->layout()->itemAt(0)->widget());
#else
        QComboBox* cb = static_cast<QComboBox*>(dialog.manualMappingTable->cellWidget(i, 2));
#endif
        if (cb && cb->currentIndex() > 0)
          plates[static_cast<size_t>(i)].manualContext = cb->currentText().toStdString();
      }

      auto footOwned = mokka::bridge::extractDefaultFootMarkers(acq);
      double pointFreq = acq->pointFrequency() > 0 ? acq->pointFrequency() : 100.0;
      double coordScale = acq->pointUnit(Point::Marker).compare("m", Qt::CaseInsensitive) == 0 ? 1.0 : 0.001;
      auto detected = mokka::biomech::detectGaitEventsForcePlate(
          plates,
          footOwned.asInput(),
          acq->firstFrame(),
          pointFreq,
          bounds[0],
          bounds[1],
          static_cast<double>(dialog.verticalForceThresholdSpinBox->value()),
          static_cast<double>(dialog.fpMinContactMsSpinBox->value()),
          50.0,
          dialog.fpUpAxisComboBox->currentData().toInt(),
          coordScale);
      gaitEvents = mokka::bridge::toMokkaEvents(detected, acq, gaitEventIds);
      error = false;
    }
    else
    {
      mokka::bridge::OwnedFootMarkerData footOwned;
      int idLH = dialog.kinLeftHeelCombo->currentData().toInt();
      int idLT = dialog.kinLeftToeCombo->currentData().toInt();
      int idRH = dialog.kinRightHeelCombo->currentData().toInt();
      int idRT = dialog.kinRightToeCombo->currentData().toInt();
      int idPv = dialog.kinPelvisCombo->currentData().toInt();

      if (idLH >= 0) footOwned.hasLH = mokka::bridge::extractMarkerTrajectory(acq, idLH, footOwned.leftHeel, footOwned.leftHeelRes);
      if (idLT >= 0) footOwned.hasLT = mokka::bridge::extractMarkerTrajectory(acq, idLT, footOwned.leftToe, footOwned.leftToeRes);
      if (idRH >= 0) footOwned.hasRH = mokka::bridge::extractMarkerTrajectory(acq, idRH, footOwned.rightHeel, footOwned.rightHeelRes);
      if (idRT >= 0) footOwned.hasRT = mokka::bridge::extractMarkerTrajectory(acq, idRT, footOwned.rightToe, footOwned.rightToeRes);
      if (idPv >= 0) footOwned.hasPelvis = mokka::bridge::extractMarkerTrajectory(acq, idPv, footOwned.pelvisCenter, footOwned.pelvisRes);

      auto method = (methodIdx == KinematicOConnorVelocity)
                        ? mokka::biomech::KinematicGaitMethod::OConnorFootVelocity
                        : mokka::biomech::KinematicGaitMethod::ZeniExcursion;
      double pointFreq = acq->pointFrequency() > 0 ? acq->pointFrequency() : 100.0;
      auto detected = mokka::biomech::detectGaitEventsKinematic(
          footOwned.asInput(),
          acq->firstFrame(),
          pointFreq,
          bounds[0],
          bounds[1],
          method,
          dialog.kinUpAxisComboBox->currentData().toInt(),
          static_cast<double>(dialog.kinMinCycleMsSpinBox->value()),
          dialog.kinCutoffSpinBox->value());
      gaitEvents = mokka::bridge::toMokkaEvents(detected, acq, gaitEventIds);
      error = false;
    }
  }
  catch (btk::Exception& e)
  {
    TOOL_LOG_ERROR(e.what());
  }
  catch (std::exception& e)
  {
    TOOL_LOG_ERROR("Unexpected error: " + QString(e.what()));
  }
  catch (...)
  {
    TOOL_LOG_ERROR("Unknown error.");
  }

  if (!error)
  {
    if (dialog.overwriteRadioButton->isChecked() && !acq->eventIds().isEmpty())
      new RemoveEvents(acq, acq->eventIds(), cmds->acquisitionCommand());
    if (!gaitEvents.isEmpty())
      new InsertEvents(acq, gaitEventIds, gaitEvents, cmds->acquisitionCommand());

    int count = gaitEvents.count();
    TOOL_LOG_INFO(QString("Detected %1 gait event(s).").arg(count));
    settings.setValue("Tools/GaitEventDetection/lastMappingMethod", dialog.mappingMethodComboBox->currentIndex());
    settings.setValue("Tools/GaitEventDetection/lastDetectionMethod", dialog.detectionMethodComboBox->currentIndex());
    return Success;
  }
  else
  {
    QMessageBox err(QMessageBox::Warning, "Gait Event Assistant",
                    "Error occurred during events detection.", QMessageBox::Ok, this->parentWidget());
    err.setInformativeText("<nobr>Check the logger for more information.</nobr>");
    err.exec();
    return Error;
  }
}

// ------------------------------------------------------------------------- //

GaitEventDetectionDialog::GaitEventDetectionDialog(QWidget* parent)
: QDialog(parent)
{
  this->setupUi(this);
  this->setupExtendedControls();

  this->manualMappingTable->verticalHeader()->setDefaultSectionSize(24);
  QHeaderView* header = this->manualMappingTable->horizontalHeader();
  header->setSectionsMovable(false);
  header->resizeSection(3, 35);
  header->setSectionResizeMode(3, QHeaderView::Fixed);
  header->resizeSection(0, 35);
  header->setSectionResizeMode(0, QHeaderView::Fixed);
  header->setSectionResizeMode(2, QHeaderView::Stretch);
  header->setSectionResizeMode(1, QHeaderView::Stretch);

  connect(this->mappingMethodComboBox, SIGNAL(currentIndexChanged(int)), this, SLOT(setMappingMethod(int)));
  connect(this->detectionMethodComboBox, SIGNAL(currentIndexChanged(int)), this, SLOT(setDetectionMethod(int)));
  connect(this->detectionOptionsButton, SIGNAL(clicked()), this, SLOT(toggleDetectionOptions()));

  QSettings settings;
  this->mappingMethodComboBox->setCurrentIndex(settings.value("Tools/GaitEventDetection/lastMappingMethod", 0).toInt());
  int lastMethod = settings.value("Tools/GaitEventDetection/lastDetectionMethod", 1).toInt();
  if (lastMethod >= 0 && lastMethod < this->detectionMethodComboBox->count())
    this->detectionMethodComboBox->setCurrentIndex(lastMethod);
  this->verticalForceThresholdSpinBox->setValue(settings.value("Tools/GaitEventDetection/verticalForceThresholdValue", 20).toInt());

  this->toggleDetectionOptions();
  this->framesInterestLabel->setVisible(false);
  this->resize(520, 490);
}

void GaitEventDetectionDialog::setupExtendedControls()
{
  this->detectionMethodComboBox->setItemText(0, tr("Vertical GRF (Classic BTK Manual)"));
  this->detectionMethodComboBox->addItem(tr("Vertical GRF (Multi-Cycle + COP Auto Left/Right)"));
  this->detectionMethodComboBox->addItem(tr("Kinematic Markers: Zeni Excursion (No Force Plate)"));
  this->detectionMethodComboBox->addItem(tr("Kinematic Markers: O'Connor Foot Velocity (No Force Plate)"));

  QWidget* fpPage = new QWidget(this->detectionOptionsStack);
  QFormLayout* fpForm = new QFormLayout(fpPage);
  fpForm->setContentsMargins(16, 4, 4, 4);
  this->fpHysteresisSpinBox = new QSpinBox(fpPage);
  this->fpHysteresisSpinBox->setRange(1, 500);
  this->fpHysteresisSpinBox->setValue(10);
  this->fpHysteresisSpinBox->setSuffix(" N");
  this->fpHysteresisSpinBox->setVisible(false);
  this->fpMinContactMsSpinBox = new QSpinBox(fpPage);
  this->fpMinContactMsSpinBox->setRange(40, 2000);
  this->fpMinContactMsSpinBox->setValue(100);
  this->fpMinContactMsSpinBox->setSuffix(" ms");
  this->fpUpAxisComboBox = new QComboBox(fpPage);
  this->fpUpAxisComboBox->addItem(tr("Auto-Detect Dominant Axis"), -1);
  this->fpUpAxisComboBox->addItem(tr("+Z Up"), 2);
  this->fpUpAxisComboBox->addItem(tr("+Y Up"), 1);
  fpForm->addRow(tr("Minimum Stance Duration:"), this->fpMinContactMsSpinBox);
  fpForm->addRow(tr("Vertical Force Axis (uses threshold above):"), this->fpUpAxisComboBox);
  this->detectionOptionsStack->addWidget(fpPage);

  QWidget* kinPage = new QWidget(this->detectionOptionsStack);
  QFormLayout* kinForm = new QFormLayout(kinPage);
  kinForm->setContentsMargins(16, 4, 4, 4);
  this->kinCutoffSpinBox = new QDoubleSpinBox(kinPage);
  this->kinCutoffSpinBox->setRange(1.0, 25.0);
  this->kinCutoffSpinBox->setValue(6.0);
  this->kinCutoffSpinBox->setSuffix(" Hz");
  this->kinMinCycleMsSpinBox = new QSpinBox(kinPage);
  this->kinMinCycleMsSpinBox->setRange(150, 2000);
  this->kinMinCycleMsSpinBox->setValue(300);
  this->kinMinCycleMsSpinBox->setSuffix(" ms");
  this->kinUpAxisComboBox = new QComboBox(kinPage);
  this->kinUpAxisComboBox->addItem(tr("Auto-Detect Vertical Axis"), -1);
  this->kinUpAxisComboBox->addItem(tr("Z Up"), 2);
  this->kinUpAxisComboBox->addItem(tr("Y Up"), 1);
  kinForm->addRow(tr("Marker Pre-Filter Cutoff (0-lag):"), this->kinCutoffSpinBox);
  kinForm->addRow(tr("Minimum Step Duration:"), this->kinMinCycleMsSpinBox);
  kinForm->addRow(tr("Vertical Axis:"), this->kinUpAxisComboBox);
  this->detectionOptionsStack->addWidget(kinPage);

  QWidget* kinMapPage = new QWidget(this->mappingStack);
  QFormLayout* mapForm = new QFormLayout(kinMapPage);
  mapForm->setContentsMargins(4, 4, 4, 4);
  this->kinLeftHeelCombo = new QComboBox(kinMapPage);
  this->kinLeftToeCombo = new QComboBox(kinMapPage);
  this->kinRightHeelCombo = new QComboBox(kinMapPage);
  this->kinRightToeCombo = new QComboBox(kinMapPage);
  this->kinPelvisCombo = new QComboBox(kinMapPage);
  mapForm->addRow(tr("Left Heel (LHEE):"), this->kinLeftHeelCombo);
  mapForm->addRow(tr("Left Toe (LTOE):"), this->kinLeftToeCombo);
  mapForm->addRow(tr("Right Heel (RHEE):"), this->kinRightHeelCombo);
  mapForm->addRow(tr("Right Toe (RTOE):"), this->kinRightToeCombo);
  mapForm->addRow(tr("Pelvis / Sacrum (for Zeni):"), this->kinPelvisCombo);
  this->mappingStack->addWidget(kinMapPage);
}

void GaitEventDetectionDialog::populateMarkerCombos(const Acquisition* const acq)
{
  QList<QComboBox*> combos;
  combos << this->kinLeftHeelCombo << this->kinLeftToeCombo
         << this->kinRightHeelCombo << this->kinRightToeCombo
         << this->kinPelvisCombo;
  for (QComboBox* cb : combos)
  {
    cb->clear();
    cb->addItem(tr("<None>"), -1);
  }
  const auto& pts = acq->points();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
      continue;
    for (QComboBox* cb : combos)
      cb->addItem(p->label, it.key());
  }

  auto selectId = [](QComboBox* cb, int id) {
    int idx = cb->findData(id);
    if (idx >= 0) cb->setCurrentIndex(idx);
  };
  Acquisition* ncAcq = const_cast<Acquisition*>(acq);
  selectId(this->kinLeftHeelCombo,  mokka::bridge::findMarkerByCandidates(ncAcq, {"LHEE", "L_HEEL", "LHEEL", "LFCC"}));
  selectId(this->kinLeftToeCombo,   mokka::bridge::findMarkerByCandidates(ncAcq, {"LTOE", "L_TOE", "LFM2", "LMT2"}));
  selectId(this->kinRightHeelCombo, mokka::bridge::findMarkerByCandidates(ncAcq, {"RHEE", "R_HEEL", "RHEEL", "RFCC"}));
  selectId(this->kinRightToeCombo,  mokka::bridge::findMarkerByCandidates(ncAcq, {"RTOE", "R_TOE", "RFM2", "RMT2"}));
  selectId(this->kinPelvisCombo,    mokka::bridge::findMarkerByCandidates(ncAcq, {"SACR", "LPSI", "RPSI", "LASI", "RASI", "PELV"}));
}

void GaitEventDetectionDialog::initialize(const Acquisition* const acq)
{
  QSettings settings;
  QList<QVariant> lastManualMapping = settings.value("Tools/GaitEventDetection/lastManualMapping").toList();
  QStringList mappingText;
  mappingText << "" << "Right" << "Left" << "General";
  this->manualMappingTable->setRowCount(acq->btkGroundReactionWrenches()->GetItemNumber());
  for (int i = 0; i < this->manualMappingTable->rowCount(); ++i)
  {
    this->manualMappingTable->setItem(i, 1, new QTableWidgetItem("Force platform #" + QString::number(i + 1)));
    QComboBox* cb = new QComboBox(this);
    cb->addItems(mappingText);
    if (lastManualMapping.count() > i)
      cb->setCurrentIndex(lastManualMapping[i].toInt());
#ifndef Q_OS_MAC
    QWidget* wdg = new QWidget;
    QHBoxLayout* layout = new QHBoxLayout(wdg);
    layout->addWidget(cb);
    layout->setAlignment(Qt::AlignVCenter);
    layout->setContentsMargins(0, 0, 0, 0);
    cb->setMaximumHeight(20);
    this->manualMappingTable->setCellWidget(i, 2, wdg);
#else
    this->manualMappingTable->setCellWidget(i, 2, cb);
#endif
    connect(cb, SIGNAL(currentIndexChanged(int)), this, SLOT(checkManualMapping()));
  }
  this->populateMarkerCombos(acq);

  if (acq->btkGroundReactionWrenches()->GetItemNumber() == 0 && this->detectionMethodComboBox->currentIndex() < 2)
    this->detectionMethodComboBox->setCurrentIndex(2);

  this->setDetectionMethod(this->detectionMethodComboBox->currentIndex());
  this->checkManualMapping();
}

void GaitEventDetectionDialog::setMappingMethod(int index)
{
  int det = this->detectionMethodComboBox->currentIndex();
  if (det >= 2)
    this->mappingStack->setCurrentIndex(2);
  else
    this->mappingStack->setCurrentIndex(index + 1);
}

void GaitEventDetectionDialog::setDetectionMethod(int index)
{
  if (this->detectionOptionsStack->isVisible())
  {
    if (index == 0) this->detectionOptionsStack->setCurrentIndex(1);
    else if (index == 1) this->detectionOptionsStack->setCurrentIndex(2);
    else this->detectionOptionsStack->setCurrentIndex(3);
  }
  this->setMappingMethod(this->mappingMethodComboBox->currentIndex());
  this->checkManualMapping();
}

void GaitEventDetectionDialog::toggleDetectionOptions()
{
  if (this->detectionOptionsStack->currentIndex() == 0)
  {
    this->detectionOptionsStack->setVisible(true);
    this->setDetectionMethod(this->detectionMethodComboBox->currentIndex());
    this->detectionOptionsButton->setIcon(QIcon(":/Resources/Images/disclosureTriangleSmallDownBlack.png"));
  }
  else
  {
    this->detectionOptionsStack->setVisible(false);
    this->detectionOptionsStack->setCurrentIndex(0);
    this->detectionOptionsButton->setIcon(QIcon(":/Resources/Images/disclosureTriangleSmallRightBlack.png"));
  }
}

void GaitEventDetectionDialog::checkManualMapping()
{
  int det = this->detectionMethodComboBox->currentIndex();
  if (det == 1)
  {
    this->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(this->manualMappingTable->rowCount() > 0);
    return;
  }
  if (det >= 2)
  {
    bool hasAnyFoot = (this->kinLeftHeelCombo->currentData().toInt() >= 0 ||
                       this->kinRightHeelCombo->currentData().toInt() >= 0 ||
                       this->kinLeftToeCombo->currentData().toInt() >= 0 ||
                       this->kinRightToeCombo->currentData().toInt() >= 0);
    this->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(hasAnyFoot);
    return;
  }

  bool hasMapping = false;
  for (int i = 0; i < this->manualMappingTable->rowCount(); ++i)
  {
#ifndef Q_OS_MAC
    QComboBox* cb = static_cast<QComboBox*>(this->manualMappingTable->cellWidget(i, 2)->layout()->itemAt(0)->widget());
#else
    QComboBox* cb = static_cast<QComboBox*>(this->manualMappingTable->cellWidget(i, 2));
#endif
    if (cb->currentIndex() != 0)
    {
      hasMapping = true;
      break;
    }
  }
  this->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(hasMapping);
}
