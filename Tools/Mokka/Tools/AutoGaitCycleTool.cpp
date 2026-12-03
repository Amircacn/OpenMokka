#include "AutoGaitCycleTool.h"
#include "BiomechBridge.h"
#include "../Acquisition.h"
#include "../ChartCycleSettingsManager.h"
#include "../MainWindow.h"
#include "../UndoCommands.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

void AutoGaitCycleTool::RegisterTool(ToolsManager* manager)
{
  manager->addEventTool(tr("Auto Gait Cycle (1-Click)"), ToolFactory<AutoGaitCycleTool>);
  manager->addEventTool(tr("Gait Spatiotemporal Metrics..."), ToolFactory<SpatiotemporalTool>);
}

AutoGaitCycleTool::AutoGaitCycleTool(QWidget* parent)
: AbstractTool("Auto Gait Cycle", parent)
{}

static bool hasUsableForcePlates(const std::vector<mokka::biomech::ForcePlateInput>& plates)
{
  for (const auto& p : plates)
  {
    if (p.force.rows() > 0 && p.force.rowwise().norm().maxCoeff() >= 20.0)
      return true;
  }
  return false;
}

static void ensureDefaultGaitCycleSetting(MainWindow* mw)
{
  if (!mw || !mw->chartCycleSettingsManager()) return;
  ChartCycleSettingsManager* mgr = mw->chartCycleSettingsManager();
  for (int i = 0; i < mgr->count(); ++i)
  {
    const auto& s = mgr->setting(i);
    if (s.leftEvents[0] == "Foot Strike" && s.leftEvents[1] == "Foot Strike" &&
        s.rightEvents[0] == "Foot Strike" && s.rightEvents[1] == "Foot Strike")
    {
      if (mgr->currentSetting() < 0)
        mgr->setCurrentSetting(i);
      return;
    }
  }
  ChartCycleSetting cs;
  cs.name = "Gait Cycle (Auto)";
  cs.horizontalAxisTitle = "Gait Cycle (%)";
  cs.calculationMethod = 0;
  cs.calculationMethodOption = nullptr;
  cs.leftEvents[0] = "Foot Strike";
  cs.leftEvents[1] = "Foot Strike";
  cs.rightEvents[0] = "Foot Strike";
  cs.rightEvents[1] = "Foot Strike";
  cs.generalEvents[0] = "General";
  cs.generalEvents[1] = "General";
  cs.rightLabelRule = 0;
  cs.leftLabelRule = 0;
  mgr->addSetting(cs);
  mgr->setCurrentSetting(mgr->count() - 1);
}

AbstractTool::RunState AutoGaitCycleTool::run(ToolCommands* cmds, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq)
    return Cancel;

  bool overwrite = true;
  if (acq->hasEvents())
  {
    QMessageBox msg(this->parentWidget());
    msg.setWindowTitle(tr("Auto Gait Cycle"));
    msg.setText(tr("This acquisition already contains %1 event(s).").arg(acq->eventCount()));
    msg.setInformativeText(tr("Replace existing events with auto-detected gait cycles, or append?"));
    QPushButton* repBtn = msg.addButton(tr("Replace"), QMessageBox::AcceptRole);
    QPushButton* appBtn = msg.addButton(tr("Append"), QMessageBox::ActionRole);
    msg.addButton(QMessageBox::Cancel);
    msg.exec();
    if (msg.clickedButton() == repBtn)
      overwrite = true;
    else if (msg.clickedButton() == appBtn)
      overwrite = false;
    else
      return Cancel;
  }

  auto plates = mokka::bridge::extractForcePlates(acq);
  auto footOwned = mokka::bridge::extractDefaultFootMarkers(acq);
  auto footIn = footOwned.asInput();
  std::vector<mokka::biomech::DetectedGaitEvent> detected;
  QString usedMethod;

  int bounds[2];
  acq->regionOfInterest(bounds[0], bounds[1]);
  double pointFreq = acq->pointFrequency() > 0 ? acq->pointFrequency() : 100.0;
  QString unit = acq->pointUnit(Point::Marker);
  double coordScale = unit.compare("m", Qt::CaseInsensitive) == 0 ? 1.0 : 0.001;

  if (hasUsableForcePlates(plates))
  {
    detected = mokka::biomech::detectGaitEventsForcePlate(
        plates, footIn, acq->firstFrame(), pointFreq, bounds[0], bounds[1],
        15.0, 100.0, 50.0, -1, coordScale);
    usedMethod = tr("Force Plate GRF (COP-Matched Left/Right)");
  }

  if (detected.empty() && (footOwned.hasLH || footOwned.hasRH || footOwned.hasLT || footOwned.hasRT))
  {
    auto kMethod = footOwned.hasPelvis
                       ? mokka::biomech::KinematicGaitMethod::ZeniExcursion
                       : mokka::biomech::KinematicGaitMethod::OConnorFootVelocity;
    detected = mokka::biomech::detectGaitEventsKinematic(
        footIn, acq->firstFrame(), pointFreq, bounds[0], bounds[1], kMethod);
    usedMethod = (kMethod == mokka::biomech::KinematicGaitMethod::ZeniExcursion)
                     ? tr("Kinematic Markers (Zeni Excursion)")
                     : tr("Kinematic Markers (O'Connor Foot Velocity)");
  }

  if (detected.empty())
  {
    QMessageBox::warning(this->parentWidget(), tr("Auto Gait Cycle"),
                         tr("Could not auto-detect gait events. Ensure either Force Plates (>20 N) or standard foot markers (LHEE/LTOE/RHEE/RTOE) exist, or use Tools -> Event -> Gait Event Detection for custom marker mapping."));
    return Cancel;
  }

  QList<int> ids;
  QList<Event*> evs = mokka::bridge::toMokkaEvents(detected, acq, ids);
  if (overwrite && !acq->eventIds().isEmpty())
    new RemoveEvents(acq, acq->eventIds(), cmds->acquisitionCommand());
  new InsertEvents(acq, ids, evs, cmds->acquisitionCommand());

  ensureDefaultGaitCycleSetting(data->mainWindow());
  TOOL_LOG_INFO(QString("Auto Gait Cycle (%1): detected %2 events.").arg(usedMethod).arg(evs.size()));

  auto summary = mokka::biomech::computeSpatiotemporalSummary(
      detected, footIn, acq->firstFrame(), pointFreq, coordScale);

  SpatiotemporalDialog dlg(summary, tr("Method: %1 (%2 events)").arg(usedMethod).arg(evs.size()),
                           this->parentWidget());
  dlg.exec();
  return Success;
}

// ---------------------------------------------------------------------------

SpatiotemporalTool::SpatiotemporalTool(QWidget* parent)
: AbstractTool("Gait Spatiotemporal Metrics", parent)
{}

void SpatiotemporalTool::RegisterTool(ToolsManager* manager)
{
  Q_UNUSED(manager);
}

AbstractTool::RunState SpatiotemporalTool::run(ToolCommands*, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasEvents())
  {
    QMessageBox::information(this->parentWidget(), tr("Gait Spatiotemporal Metrics"),
                             tr("No gait events present yet. Run Auto Gait Cycle or Gait Event Detection first."));
    return Cancel;
  }

  auto events = mokka::bridge::fromMokkaEvents(acq);
  auto footOwned = mokka::bridge::extractDefaultFootMarkers(acq);
  QString unit = acq->pointUnit(Point::Marker);
  double coordScale = unit.compare("m", Qt::CaseInsensitive) == 0 ? 1.0 : 0.001;
  double pointFreq = acq->pointFrequency() > 0 ? acq->pointFrequency() : 100.0;
  auto summary = mokka::biomech::computeSpatiotemporalSummary(
      events, footOwned.asInput(), acq->firstFrame(), pointFreq, coordScale);

  SpatiotemporalDialog dlg(summary, tr("Computed from %1 acquisition events").arg(acq->eventCount()),
                           this->parentWidget());
  dlg.exec();
  return Cancel;
}

// ---------------------------------------------------------------------------

SpatiotemporalDialog::SpatiotemporalDialog(const mokka::biomech::SpatiotemporalSummary& s,
                                           const QString& subtitle,
                                           QWidget* parent)
: QDialog(parent), m_Summary(s)
{
  this->setWindowTitle(tr("Spatiotemporal Gait Analysis"));
  this->resize(800, 220);
  QVBoxLayout* root = new QVBoxLayout(this);
  root->addWidget(new QLabel("<b>" + subtitle + "</b>", this));

  QStringList headers;
  headers << tr("Side") << tr("Cycles") << tr("Stride Time (s)")
          << tr("Stance (%)") << tr("Swing (%)") << tr("Double Support (%)")
          << tr("Cadence (steps/min)") << tr("Stride Len (m)") << tr("Step Len (m)") << tr("Speed (m/s)");
  this->mp_Table = new QTableWidget(2, headers.size(), this);
  this->mp_Table->setHorizontalHeaderLabels(headers);
  this->mp_Table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  this->mp_Table->setEditTriggers(QAbstractItemView::NoEditTriggers);

  auto fillRow = [&](int r, const QString& side, int cycles, double strideT,
                     double stance, double swing, double strideL, double stepL) {
    this->mp_Table->setItem(r, 0, new QTableWidgetItem(side));
    this->mp_Table->setItem(r, 1, new QTableWidgetItem(QString::number(cycles)));
    this->mp_Table->setItem(r, 2, new QTableWidgetItem(QString::number(strideT, 'f', 3)));
    this->mp_Table->setItem(r, 3, new QTableWidgetItem(QString::number(stance, 'f', 1)));
    this->mp_Table->setItem(r, 4, new QTableWidgetItem(QString::number(swing, 'f', 1)));
    this->mp_Table->setItem(r, 5, new QTableWidgetItem(QString::number(s.doubleSupportPct, 'f', 1)));
    this->mp_Table->setItem(r, 6, new QTableWidgetItem(QString::number(s.cadenceStepsPerMin, 'f', 1)));
    this->mp_Table->setItem(r, 7, new QTableWidgetItem(QString::number(strideL, 'f', 3)));
    this->mp_Table->setItem(r, 8, new QTableWidgetItem(QString::number(stepL, 'f', 3)));
    this->mp_Table->setItem(r, 9, new QTableWidgetItem(QString::number(s.walkingSpeedMps, 'f', 3)));
  };

  fillRow(0, tr("Left"), s.leftCycleCount, s.leftStrideTimeSec, s.leftStancePct, s.leftSwingPct,
          s.leftStrideLengthM, s.leftStepLengthM);
  fillRow(1, tr("Right"), s.rightCycleCount, s.rightStrideTimeSec, s.rightStancePct, s.rightSwingPct,
          s.rightStrideLengthM, s.rightStepLengthM);

  root->addWidget(this->mp_Table, 1);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Close, this);
  QPushButton* exportBtn = bbox->addButton(tr("Export CSV..."), QDialogButtonBox::ActionRole);
  root->addWidget(bbox);

  connect(exportBtn, SIGNAL(clicked()), this, SLOT(onExportCsv()));
  connect(bbox, SIGNAL(rejected()), this, SLOT(reject()));
}

void SpatiotemporalDialog::onExportCsv()
{
  QString path = QFileDialog::getSaveFileName(this, tr("Export Spatiotemporal CSV"),
                                              "gait_spatiotemporal.csv", tr("CSV (*.csv)"));
  if (path.isEmpty()) return;
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
  QTextStream out(&f);
  const auto& s = this->m_Summary;
  out << "Side,Cycles,StrideTime_s,Stance_pct,Swing_pct,DoubleSupport_pct,Cadence_steps_min,StrideLength_m,StepLength_m,Speed_m_s\n";
  out << "Left," << s.leftCycleCount << "," << s.leftStrideTimeSec << ","
      << s.leftStancePct << "," << s.leftSwingPct << "," << s.doubleSupportPct << ","
      << s.cadenceStepsPerMin << "," << s.leftStrideLengthM << "," << s.leftStepLengthM << ","
      << s.walkingSpeedMps << "\n";
  out << "Right," << s.rightCycleCount << "," << s.rightStrideTimeSec << ","
      << s.rightStancePct << "," << s.rightSwingPct << "," << s.doubleSupportPct << ","
      << s.cadenceStepsPerMin << "," << s.rightStrideLengthM << "," << s.rightStepLengthM << ","
      << s.walkingSpeedMps << "\n";
}
