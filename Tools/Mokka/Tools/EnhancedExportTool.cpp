#include "EnhancedExportTool.h"
#include "BiomechBridge.h"
#include "../Acquisition.h"
#include "../MainWindow.h"
#include "Biomech/GapFilling.h"
#include "Biomech/SignalProcessing.h"
#include "Biomech/GaitAnalysis.h"

#include <btkAcquisitionFileReader.h>
#include <btkAcquisitionFileWriter.h>
#include <btkForcePlatformsExtractor.h>
#include <btkGroundReactionWrenchFilter.h>

#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QTextStream>
#include <QVBoxLayout>

void EnhancedExportRegistrar::RegisterTools(ToolsManager* manager)
{
  manager->addAcquisitionTool(QObject::tr("Export Cycle-Normalized CSV (0-100%)..."), ToolFactory<ExportCycleNormalizedTool>);
  manager->addAcquisitionTool(QObject::tr("Batch Pipeline Processor (Folder)..."), ToolFactory<BatchPipelineTool>);
}

ExportCycleNormalizedTool::ExportCycleNormalizedTool(QWidget* parent)
: AbstractTool("Export Cycle-Normalized CSV", parent)
{}

namespace {
struct CurveColumn101
{
  QString name;
  std::vector<double> mean;
  std::vector<double> sd;
};
} // namespace

static std::vector<std::pair<int, int>> findContextCycleBounds(
    const std::vector<mokka::biomech::DetectedGaitEvent>& events,
    const std::string& context,
    int firstFrame,
    int nFrames)
{
  std::vector<int> fss;
  for (const auto& e : events)
  {
    if (e.context == context && e.label == "Foot Strike")
    {
      int idx = e.frame - firstFrame;
      if (idx >= 0 && idx < nFrames)
        fss.push_back(idx);
    }
  }
  std::sort(fss.begin(), fss.end());
  std::vector<std::pair<int, int>> bounds;
  for (size_t i = 0; i + 1 < fss.size(); ++i)
  {
    if (fss[i + 1] > fss[i] + 2)
      bounds.emplace_back(fss[i], fss[i + 1]);
  }
  return bounds;
}

AbstractTool::RunState ExportCycleNormalizedTool::run(ToolCommands*, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasEvents())
  {
    QMessageBox::information(this->parentWidget(), tr("Export Cycle-Normalized CSV"),
                             tr("Detect gait events (e.g. Auto Gait Cycle) before exporting 0-100% normalized curves."));
    return Cancel;
  }

  QString path = QFileDialog::getSaveFileName(this->parentWidget(),
                                              tr("Export 0-100% Cycle-Normalized Ensemble CSV"),
                                              "gait_cycles_101.csv", tr("CSV (*.csv)"));
  if (path.isEmpty()) return Cancel;

  auto events = mokka::bridge::fromMokkaEvents(acq);
  int ff = acq->firstFrame();
  int nPointFrames = acq->pointFrameNumber();
  auto leftCycles = findContextCycleBounds(events, "Left", ff, nPointFrames);
  auto rightCycles = findContextCycleBounds(events, "Right", ff, nPointFrames);

  if (leftCycles.empty() && rightCycles.empty())
  {
    QMessageBox::warning(this->parentWidget(), tr("Export Cycle-Normalized CSV"),
                         tr("Need at least two 'Foot Strike' events on Left or Right side to form a cycle."));
    return Cancel;
  }

  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    return Error;
  QTextStream out(&file);

  QList<CurveColumn101> cols;

  auto appendSide = [&](const std::string& sideName, const std::vector<std::pair<int, int>>& cycles) {
    if (cycles.empty()) return;
    const auto& pts = acq->points();
    auto btkPts = acq->btkAcquisition()->GetPoints();
    for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
    {
      Point* p = it.value();
      auto bp = btkPts->GetItem(p->btkidx);
      const auto& pv = bp->GetValues();
      const QString axes[3] = {"X", "Y", "Z"};
      for (int axis = 0; axis < 3; ++axis)
      {
        Eigen::VectorXd series(pv.rows());
        for (int r = 0; r < pv.rows(); ++r) series(r) = pv(r, axis);
        auto ens = mokka::biomech::computeEnsemble101(series, cycles);
        CurveColumn101 cc;
        cc.name = QString::fromStdString(sideName) + "_" + p->label + "_" + axes[axis];
        cc.mean = std::move(ens.mean);
        cc.sd = std::move(ens.sd);
        cols.append(cc);
      }
    }
    int ratio = std::max(1, acq->analogSamplePerPointFrame());
    const auto& analogs = acq->analogs();
    auto btkAnalogs = acq->btkAcquisition()->GetAnalogs();
    for (auto it = analogs.constBegin(); it != analogs.constEnd(); ++it)
    {
      Analog* a = it.value();
      auto ba = btkAnalogs->GetItem(a->btkidx);
      const auto& av = ba->GetValues();
      if (av.rows() < ratio) continue;
      Eigen::VectorXd ds(nPointFrames);
      for (int f = 0; f < nPointFrames; ++f)
      {
        int aIdx = std::min<int>(f * ratio, av.rows() - 1);
        ds(f) = av(aIdx);
      }
      auto ens = mokka::biomech::computeEnsemble101(ds, cycles);
      CurveColumn101 cc;
      cc.name = QString::fromStdString(sideName) + "_" + a->label;
      cc.mean = std::move(ens.mean);
      cc.sd = std::move(ens.sd);
      cols.append(cc);
    }
  };

  appendSide("Left", leftCycles);
  appendSide("Right", rightCycles);

  out << "GaitCycle_Pct";
  for (const auto& c : cols)
    out << "," << c.name << "_Mean," << c.name << "_SD";
  out << "\n";

  for (size_t pct = 0; pct <= 100; ++pct)
  {
    out << pct;
    for (const auto& c : cols)
    {
      double m = pct < c.mean.size() ? c.mean[pct] : 0.0;
      double s = pct < c.sd.size() ? c.sd[pct] : 0.0;
      out << "," << m << "," << s;
    }
    out << "\n";
  }

  TOOL_LOG_INFO(QString("Exported 0-100% normalized ensemble CSV (%1 curves) to %2").arg(cols.size()).arg(path));
  QMessageBox::information(this->parentWidget(), tr("Export Complete"),
                           tr("Exported %1 ensemble Mean +/- SD curves (0-100% gait cycle) to:\n%2")
                           .arg(cols.size()).arg(path));
  return Cancel;
}

// ===========================================================================
// Batch Pipeline Processor (Folder)
// ===========================================================================

BatchPipelineTool::BatchPipelineTool(QWidget* parent)
: AbstractTool("Batch Pipeline Processor", parent)
{}

AbstractTool::RunState BatchPipelineTool::run(ToolCommands*, ToolsData* const)
{
  QDialog dlg(this->parentWidget());
  dlg.setWindowTitle(tr("Batch C3D Processing Pipeline"));
  dlg.resize(560, 420);
  QVBoxLayout* root = new QVBoxLayout(&dlg);

  QFormLayout* pathForm = new QFormLayout();
  QLineEdit* inEdit = new QLineEdit(&dlg);
  QPushButton* inBtn = new QPushButton(tr("Browse..."), &dlg);
  QHBoxLayout* inRow = new QHBoxLayout();
  inRow->addWidget(inEdit, 1);
  inRow->addWidget(inBtn);
  pathForm->addRow(tr("Input C3D Folder:"), inRow);

  QLineEdit* outEdit = new QLineEdit(&dlg);
  QPushButton* outBtn = new QPushButton(tr("Browse..."), &dlg);
  QHBoxLayout* outRow = new QHBoxLayout();
  outRow->addWidget(outEdit, 1);
  outRow->addWidget(outBtn);
  pathForm->addRow(tr("Output Folder:"), outRow);
  root->addLayout(pathForm);

  QGroupBox* stepsGrp = new QGroupBox(tr("Pipeline Steps Applied to Each C3D"), &dlg);
  QFormLayout* stepsForm = new QFormLayout(stepsGrp);
  QCheckBox* gapChk = new QCheckBox(tr("Auto-Fill Marker Gaps (Auto Smart)"), stepsGrp);
  gapChk->setChecked(true);
  QSpinBox* gapMaxSpin = new QSpinBox(stepsGrp);
  gapMaxSpin->setRange(1, 1000);
  gapMaxSpin->setValue(30);
  gapMaxSpin->setSuffix(" frames max");
  stepsForm->addRow(gapChk, gapMaxSpin);

  QCheckBox* filtChk = new QCheckBox(tr("Despike + Zero-Lag Butterworth Low-Pass Markers"), stepsGrp);
  filtChk->setChecked(true);
  QDoubleSpinBox* cutSpin = new QDoubleSpinBox(stepsGrp);
  cutSpin->setRange(1.0, 25.0);
  cutSpin->setValue(6.0);
  cutSpin->setSuffix(" Hz");
  stepsForm->addRow(filtChk, cutSpin);

  QCheckBox* emgChk = new QCheckBox(tr("Create Quick EMG Envelopes (<EMG>_ENV)"), stepsGrp);
  emgChk->setChecked(true);
  stepsForm->addRow(emgChk);

  QCheckBox* gaitChk = new QCheckBox(tr("Auto-Detect Gait Events + Export Metrics CSV"), stepsGrp);
  gaitChk->setChecked(true);
  stepsForm->addRow(gaitChk);
  root->addWidget(stepsGrp);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  bbox->button(QDialogButtonBox::Ok)->setText(tr("Run Batch"));
  root->addWidget(bbox);

  QObject::connect(inBtn, &QPushButton::clicked, &dlg, [&]() {
    QString d = QFileDialog::getExistingDirectory(&dlg, tr("Select Input C3D Folder"));
    if (!d.isEmpty())
    {
      inEdit->setText(d);
      if (outEdit->text().isEmpty()) outEdit->setText(d + "/MokkaPro_Cleaned");
    }
  });
  QObject::connect(outBtn, &QPushButton::clicked, &dlg, [&]() {
    QString d = QFileDialog::getExistingDirectory(&dlg, tr("Select Output Folder"));
    if (!d.isEmpty()) outEdit->setText(d);
  });
  QObject::connect(bbox, SIGNAL(accepted()), &dlg, SLOT(accept()));
  QObject::connect(bbox, SIGNAL(rejected()), &dlg, SLOT(reject()));

  if (dlg.exec() != QDialog::Accepted) return Cancel;

  QDir inDir(inEdit->text().trimmed());
  QString outPath = outEdit->text().trimmed();
  if (!inDir.exists() || outPath.isEmpty()) return Cancel;

  QDir().mkpath(outPath);
  QStringList c3ds = inDir.entryList(QStringList() << "*.c3d" << "*.C3D", QDir::Files);
  if (c3ds.isEmpty())
  {
    QMessageBox::information(this->parentWidget(), tr("Batch Processor"), tr("No .c3d files found in folder."));
    return Cancel;
  }

  int okCount = 0;
  for (const QString& fname : c3ds)
  {
    try
    {
      auto reader = btk::AcquisitionFileReader::New();
      reader->SetFilename(inDir.filePath(fname).toStdString());
      reader->Update();
      btk::Acquisition::Pointer bacq = reader->GetOutput();
      double pFs = bacq->GetPointFrequency() > 0 ? bacq->GetPointFrequency() : 100.0;
      double aFs = bacq->GetAnalogFrequency() > 0 ? bacq->GetAnalogFrequency() : 1000.0;
      int ff = bacq->GetFirstFrame();
      int lf = bacq->GetLastFrame();

      for (auto it = bacq->BeginPoint(); it != bacq->EndPoint(); ++it)
      {
        if ((*it)->GetType() != btk::Point::Marker) continue;
        const auto& pv = (*it)->GetValues();
        const auto& pr = (*it)->GetResiduals();
        mokka::biomech::TrajectoryMatrix coords(pv.rows(), 3);
        mokka::biomech::ResidualVector res(pr.rows());
        for (int r = 0; r < pv.rows(); ++r)
        {
          coords(r, 0) = pv(r, 0); coords(r, 1) = pv(r, 1); coords(r, 2) = pv(r, 2);
          res(r) = (r < pr.rows()) ? pr(r) : 0.0;
        }
        if (gapChk->isChecked())
        {
          std::vector<mokka::biomech::DonorTrajectory> noDonors;
          mokka::biomech::fillAllMarkerGaps(coords, res, mokka::biomech::GapFillMethod::AutoSmart,
                                            noDonors, gapMaxSpin->value());
        }
        if (filtChk->isChecked())
        {
          mokka::biomech::despikeTrajectory(coords, res, 4.0, 4);
          coords = mokka::biomech::butterworthTrajectory(coords, res, pFs, cutSpin->value(), 2, true);
        }
        btk::Point::Values nv(pv.rows(), 3);
        btk::Point::Residuals nr(pr.rows());
        for (int r = 0; r < pv.rows(); ++r)
        {
          nv(r, 0) = coords(r, 0); nv(r, 1) = coords(r, 1); nv(r, 2) = coords(r, 2);
          if (r < nr.rows()) nr(r) = res(r);
        }
        (*it)->SetValues(nv);
        (*it)->SetResiduals(nr);
      }

      if (emgChk->isChecked())
      {
        btk::AnalogCollection::Pointer newEmgs = btk::AnalogCollection::New();
        for (auto it = bacq->BeginAnalog(); it != bacq->EndAnalog(); ++it)
        {
          QString lbl = QString::fromStdString((*it)->GetLabel());
          if (!lbl.contains("EMG", Qt::CaseInsensitive)) continue;
          const auto& av = (*it)->GetValues();
          Eigen::VectorXd sig(av.rows());
          for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);
          Eigen::VectorXd env = mokka::biomech::runEmgEnvelopePipeline(sig, aFs, 50.0, 20.0, 450.0, 6.0, false, 50);
          auto nb = btk::Analog::New((lbl + "_ENV").toStdString(), (*it)->GetFrameNumber());
          nb->SetUnit((*it)->GetUnit());
          btk::Analog::Values nv(av.rows(), 1);
          for (int r = 0; r < av.rows(); ++r) nv(r) = env(r);
          nb->SetValues(nv);
          newEmgs->InsertItem(nb);
        }
        for (auto it = newEmgs->Begin(); it != newEmgs->End(); ++it)
          bacq->GetAnalogs()->InsertItem(*it);
      }

      if (gaitChk->isChecked())
      {
        std::vector<mokka::biomech::DetectedGaitEvent> events;
        auto fpExt = btk::ForcePlatformsExtractor::New();
        fpExt->SetInput(bacq);
        auto grw = btk::GroundReactionWrenchFilter::New();
        grw->SetInput(fpExt->GetOutput());
        grw->Update();
        std::vector<mokka::biomech::ForcePlateInput> plates;
        for (int i = 0; i < grw->GetOutput()->GetItemNumber(); ++i)
        {
          auto w = grw->GetOutput()->GetItem(i);
          if (!w || !w->GetForce()) continue;
          mokka::biomech::ForcePlateInput fp;
          fp.plateIndex = i;
          fp.samplePerPointFrame = std::max(1, bacq->GetNumberAnalogSamplePerFrame());
          fp.manualContext = "Auto";
          const auto& fv = w->GetForce()->GetValues();
          fp.force = mokka::biomech::TrajectoryMatrix::Zero(fv.rows(), 3);
          fp.position = mokka::biomech::TrajectoryMatrix::Zero(fv.rows(), 3);
          for (int r = 0; r < fv.rows(); ++r)
          {
            fp.force(r, 0) = fv(r, 0); fp.force(r, 1) = fv(r, 1); fp.force(r, 2) = fv(r, 2);
            if (w->GetPosition() && r < w->GetPosition()->GetValues().rows())
            {
              fp.position(r, 0) = w->GetPosition()->GetValues()(r, 0);
              fp.position(r, 1) = w->GetPosition()->GetValues()(r, 1);
              fp.position(r, 2) = w->GetPosition()->GetValues()(r, 2);
            }
          }
          if (fp.force.rows() > 0 && fp.force.rowwise().norm().maxCoeff() >= 20.0)
            plates.push_back(std::move(fp));
        }

        mokka::biomech::FootMarkerSetInput emptyFoot;
        if (!plates.empty())
        {
          events = mokka::biomech::detectGaitEventsForcePlate(plates, emptyFoot, ff, pFs, ff, lf);
        }
        if (!events.empty())
        {
          bacq->ClearEvents();
          for (const auto& ev : events)
          {
            auto bev = btk::Event::New(ev.label, ev.timeSec, ev.context, btk::Event::Unknown, "", ev.description,
                                       ev.iconId);
            bev->SetFrame(ev.frame);
            bacq->AppendEvent(bev);
          }
          auto s = mokka::biomech::computeSpatiotemporalSummary(events, emptyFoot, ff, pFs, 0.001);
          QFile csv(QDir(outPath).filePath(QFileInfo(fname).completeBaseName() + "_spatiotemporal.csv"));
          if (csv.open(QIODevice::WriteOnly | QIODevice::Text))
          {
            QTextStream sout(&csv);
            sout << "Side,Cycles,StrideTime_s,Stance_pct,Swing_pct,DoubleSupport_pct,Cadence_steps_min\n";
            sout << "Left," << s.leftCycleCount << "," << s.leftStrideTimeSec << ","
                 << s.leftStancePct << "," << s.leftSwingPct << "," << s.doubleSupportPct << ","
                 << s.cadenceStepsPerMin << "\n";
            sout << "Right," << s.rightCycleCount << "," << s.rightStrideTimeSec << ","
                 << s.rightStancePct << "," << s.rightSwingPct << "," << s.doubleSupportPct << ","
                 << s.cadenceStepsPerMin << "\n";
          }
        }
      }

      auto writer = btk::AcquisitionFileWriter::New();
      writer->SetInput(bacq);
      writer->SetFilename(QDir(outPath).filePath(fname).toStdString());
      writer->Update();
      ++okCount;
    }
    catch (std::exception& ex)
    {
      TOOL_LOG_WARNING(QString("Batch error on %1: %2").arg(fname, ex.what()));
    }
  }

  TOOL_LOG_INFO(QString("Batch pipeline processed %1 / %2 C3D file(s) -> %3").arg(okCount).arg(c3ds.size()).arg(outPath));
  QMessageBox::information(this->parentWidget(), tr("Batch Complete"),
                           tr("Processed %1 / %2 C3D files into:\n%3").arg(okCount).arg(c3ds.size()).arg(outPath));
  return Cancel;
}
