#include "EmgForceTools.h"
#include "BiomechBridge.h"
#include "../Acquisition.h"
#include "../UndoCommands.h"
#include "Biomech/SignalProcessing.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

void EmgForceToolsRegistrar::RegisterTools(ToolsManager* manager)
{
  manager->addAnalogTool(QObject::tr("Quick EMG Pipeline (Filter + Envelope)..."), ToolFactory<QuickEmgPipelineTool>);
  manager->addAnalogTool(QObject::tr("Notch Filter (50/60 Hz Powerline)..."), ToolFactory<NotchAnalogTool>);
  manager->addAnalogTool(QObject::tr("Fast EMG Analysis (Fatigue && Onset)..."), ToolFactory<FastEmgAnalysisTool>);
  manager->addAnalogTool(QObject::tr("Force Plate && Balance COP Report..."), ToolFactory<ForceBalanceReportTool>);
}

static QListWidget* buildAnalogCheckList(Acquisition* acq, const QList<int>& preselected,
                                         bool autoMatchEmgIfEmpty, QWidget* parent)
{
  QListWidget* list = new QListWidget(parent);
  const auto& analogs = acq->analogs();
  bool anyPre = !preselected.isEmpty();
  for (auto it = analogs.constBegin(); it != analogs.constEnd(); ++it)
  {
    Analog* a = it.value();
    QListWidgetItem* item = new QListWidgetItem(a->label + " [" + a->unit + "]", list);
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    bool chk = false;
    if (anyPre)
      chk = preselected.contains(it.key());
    else if (autoMatchEmgIfEmpty)
      chk = a->label.contains("EMG", Qt::CaseInsensitive) ||
            a->unit.compare("V", Qt::CaseInsensitive) == 0 ||
            a->unit.compare("mV", Qt::CaseInsensitive) == 0;
    else
      chk = true;
    item->setCheckState(chk ? Qt::Checked : Qt::Unchecked);
    item->setData(Qt::UserRole, it.key());
  }
  return list;
}

static QList<int> checkedIds(QListWidget* list)
{
  QList<int> ids;
  for (int i = 0; i < list->count(); ++i)
    if (list->item(i)->checkState() == Qt::Checked)
      ids.append(list->item(i)->data(Qt::UserRole).toInt());
  return ids;
}

// ===========================================================================
// 1. Quick EMG Pipeline
// ===========================================================================

QuickEmgPipelineTool::QuickEmgPipelineTool(QWidget* parent)
: AbstractTool("Quick EMG Pipeline", parent)
{}

AbstractTool::RunState QuickEmgPipelineTool::run(ToolCommands* cmds, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasAnalogs())
  {
    QMessageBox::information(this->parentWidget(), tr("Quick EMG Pipeline"),
                             tr("Load an acquisition with analog/EMG channels first."));
    return Cancel;
  }

  QDialog dlg(this->parentWidget());
  dlg.setWindowTitle(tr("Quick EMG Processing Pipeline"));
  dlg.resize(560, 540);
  QVBoxLayout* root = new QVBoxLayout(&dlg);

  QGroupBox* chGrp = new QGroupBox(tr("Target EMG / Analog Channels"), &dlg);
  QVBoxLayout* chLay = new QVBoxLayout(chGrp);
  QListWidget* list = buildAnalogCheckList(acq, data->explorerSelectedItems(AnalogType), true, chGrp);
  chLay->addWidget(list, 1);
  QHBoxLayout* selRow = new QHBoxLayout();
  QPushButton* allBtn = new QPushButton(tr("All"), chGrp);
  QPushButton* noneBtn = new QPushButton(tr("None"), chGrp);
  selRow->addWidget(allBtn);
  selRow->addWidget(noneBtn);
  selRow->addStretch(1);
  chLay->addLayout(selRow);
  root->addWidget(chGrp, 1);

  QGroupBox* optGrp = new QGroupBox(tr("EMG Pipeline Parameters (Fs = %1 Hz)").arg(acq->analogFrequency()), &dlg);
  QFormLayout* form = new QFormLayout(optGrp);

  QCheckBox* notchChk = new QCheckBox(tr("Apply Powerline Notch Filter (also DC offset removal)"), optGrp);
  notchChk->setChecked(true);
  QComboBox* notchHzCombo = new QComboBox(optGrp);
  notchHzCombo->addItem("50 Hz", 50.0);
  notchHzCombo->addItem("60 Hz", 60.0);
  form->addRow(notchChk, notchHzCombo);

  QDoubleSpinBox* bpLow = new QDoubleSpinBox(optGrp);
  bpLow->setRange(1.0, 200.0);
  bpLow->setValue(20.0);
  bpLow->setSuffix(" Hz");
  QDoubleSpinBox* bpHigh = new QDoubleSpinBox(optGrp);
  double nyq = std::max(50.0, 0.45 * acq->analogFrequency());
  bpHigh->setRange(50.0, nyq);
  bpHigh->setValue(std::min(450.0, nyq));
  bpHigh->setSuffix(" Hz");
  QHBoxLayout* bpRow = new QHBoxLayout();
  bpRow->addWidget(bpLow);
  bpRow->addWidget(new QLabel("to"));
  bpRow->addWidget(bpHigh);
  form->addRow(tr("Band-Pass (0-lag Butterworth):"), bpRow);

  QComboBox* envMode = new QComboBox(optGrp);
  envMode->addItem(tr("Full-Wave Rectify + Low-Pass Envelope"), 0);
  envMode->addItem(tr("Moving RMS Envelope"), 1);
  QDoubleSpinBox* envParam = new QDoubleSpinBox(optGrp);
  envParam->setRange(1.0, 500.0);
  envParam->setValue(6.0);
  envParam->setSuffix(" Hz");
  QHBoxLayout* envRow = new QHBoxLayout();
  envRow->addWidget(envMode);
  envRow->addWidget(envParam);
  form->addRow(tr("Envelope Method:"), envRow);

  QCheckBox* mvcChk = new QCheckBox(tr("Normalize to Peak (% of trial peak / MVC)"), optGrp);
  mvcChk->setChecked(false);
  form->addRow(mvcChk);

  QRadioButton* createNewRadio = new QRadioButton(tr("Create new '<Channel>_ENV' channels (recommended)"), optGrp);
  QRadioButton* overwriteRadio = new QRadioButton(tr("Overwrite selected channels in-place"), optGrp);
  createNewRadio->setChecked(true);
  form->addRow(createNewRadio);
  form->addRow(overwriteRadio);
  root->addWidget(optGrp);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  root->addWidget(bbox);

  QObject::connect(allBtn, &QPushButton::clicked, &dlg, [list]() {
    for (int i = 0; i < list->count(); ++i) list->item(i)->setCheckState(Qt::Checked);
  });
  QObject::connect(noneBtn, &QPushButton::clicked, &dlg, [list]() {
    for (int i = 0; i < list->count(); ++i) list->item(i)->setCheckState(Qt::Unchecked);
  });
  QObject::connect(envMode, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [envParam](int idx) {
    if (idx == 0) { envParam->setRange(1.0, 50.0); envParam->setValue(6.0); envParam->setSuffix(" Hz"); }
    else          { envParam->setRange(10.0, 500.0); envParam->setValue(50.0); envParam->setSuffix(" ms"); }
  });
  QObject::connect(bbox, SIGNAL(accepted()), &dlg, SLOT(accept()));
  QObject::connect(bbox, SIGNAL(rejected()), &dlg, SLOT(reject()));

  if (dlg.exec() != QDialog::Accepted) return Cancel;
  QList<int> ids = checkedIds(list);
  if (ids.isEmpty()) return Cancel;

  double notchHz = notchChk->isChecked() ? notchHzCombo->currentData().toDouble() : 0.0;
  double bpL = bpLow->value();
  double bpH = bpHigh->value();
  bool useRms = (envMode->currentIndex() == 1);
  double envCut = useRms ? 6.0 : envParam->value();
  int rmsMs = useRms ? static_cast<int>(envParam->value()) : 50;
  bool normMvc = mvcChk->isChecked();

  double fs = acq->analogFrequency() > 0 ? acq->analogFrequency() : 1000.0;
  const auto& analogs = acq->analogs();
  auto btkAnalogs = acq->btkAcquisition()->GetAnalogs();

  if (overwriteRadio->isChecked())
  {
    QList<int> modIds;
    QSharedPointer<QList<btk::Analog::Values>> modVals(new QList<btk::Analog::Values>());
    for (int id : ids)
    {
      if (!analogs.contains(id)) continue;
      auto ba = btkAnalogs->GetItem(analogs[id]->btkidx);
      const auto& av = ba->GetValues();
      Eigen::VectorXd sig(av.rows());
      for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);
      Eigen::VectorXd out = mokka::biomech::runEmgEnvelopePipeline(sig, fs, notchHz, bpL, bpH, envCut, useRms, rmsMs);
      if (normMvc && out.size() > 0)
        out = mokka::biomech::normalizePercentMVC(out, out.maxCoeff());
      btk::Analog::Values nv(av.rows(), 1);
      for (int r = 0; r < av.rows(); ++r) nv(r) = out(r);
      modIds.append(id);
      modVals->append(nv);
    }
    new SetAnalogsValues(acq, modIds, modVals, cmds->acquisitionCommand());
  }
  else
  {
    QList<int> newIds;
    btk::AnalogCollection::Pointer newCol = btk::AnalogCollection::New();
    for (int id : ids)
    {
      if (!analogs.contains(id)) continue;
      Analog* src = analogs[id];
      auto ba = btkAnalogs->GetItem(src->btkidx);
      const auto& av = ba->GetValues();
      Eigen::VectorXd sig(av.rows());
      for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);
      Eigen::VectorXd out = mokka::biomech::runEmgEnvelopePipeline(sig, fs, notchHz, bpL, bpH, envCut, useRms, rmsMs);
      if (normMvc && out.size() > 0)
        out = mokka::biomech::normalizePercentMVC(out, out.maxCoeff());

      btk::Analog::Pointer nb = btk::Analog::New((src->label + "_ENV").toStdString(), ba->GetFrameNumber());
      nb->SetUnit(normMvc ? "%MVC" : src->unit.toStdString());
      nb->SetGain(ba->GetGain());
      nb->SetScale(ba->GetScale());
      nb->SetOffset(0);
      btk::Analog::Values nv(av.rows(), 1);
      for (int r = 0; r < av.rows(); ++r) nv(r) = out(r);
      nb->SetValues(nv);
      newCol->InsertItem(nb);
      newIds.append(acq->generateNewAnalogId());
    }
    new CreateAnalogs(acq, newIds, newCol, cmds->acquisitionCommand());
  }
  TOOL_LOG_INFO(QString("Processed EMG envelope pipeline on %1 channel(s).").arg(ids.size()));
  return Success;
}

// ===========================================================================
// 2. Powerline Notch Filter Tool
// ===========================================================================

NotchAnalogTool::NotchAnalogTool(QWidget* parent)
: AbstractTool("Powerline Notch Filter", parent)
{}

AbstractTool::RunState NotchAnalogTool::run(ToolCommands* cmds, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasAnalogs())
  {
    QMessageBox::information(this->parentWidget(), tr("Notch Filter"),
                             tr("Load an acquisition with analog channels first."));
    return Cancel;
  }

  QDialog dlg(this->parentWidget());
  dlg.setWindowTitle(tr("Zero-Phase Powerline Notch Filter (50/60 Hz)"));
  dlg.resize(460, 440);
  QVBoxLayout* root = new QVBoxLayout(&dlg);
  QListWidget* list = buildAnalogCheckList(acq, data->explorerSelectedItems(AnalogType), false, &dlg);
  root->addWidget(list, 1);

  QFormLayout* form = new QFormLayout();
  QComboBox* freqCombo = new QComboBox(&dlg);
  freqCombo->addItem("50 Hz", 50.0);
  freqCombo->addItem("60 Hz", 60.0);
  QDoubleSpinBox* qSpin = new QDoubleSpinBox(&dlg);
  qSpin->setRange(5.0, 60.0);
  qSpin->setValue(30.0);
  QCheckBox* harmChk = new QCheckBox(tr("Also remove 2nd & 3rd harmonics (100/150 Hz or 120/180 Hz)"), &dlg);
  harmChk->setChecked(true);
  form->addRow(tr("Mains Frequency:"), freqCombo);
  form->addRow(tr("Quality Factor (Q):"), qSpin);
  form->addRow(harmChk);
  root->addLayout(form);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  root->addWidget(bbox);
  QObject::connect(bbox, SIGNAL(accepted()), &dlg, SLOT(accept()));
  QObject::connect(bbox, SIGNAL(rejected()), &dlg, SLOT(reject()));

  if (dlg.exec() != QDialog::Accepted) return Cancel;
  QList<int> ids = checkedIds(list);
  if (ids.isEmpty()) return Cancel;

  double fs = acq->analogFrequency() > 0 ? acq->analogFrequency() : 1000.0;
  double f0 = freqCombo->currentData().toDouble();
  double q = qSpin->value();
  bool harmonics = harmChk->isChecked();

  const auto& analogs = acq->analogs();
  auto btkAnalogs = acq->btkAcquisition()->GetAnalogs();
  QList<int> modIds;
  QSharedPointer<QList<btk::Analog::Values>> modVals(new QList<btk::Analog::Values>());

  for (int id : ids)
  {
    if (!analogs.contains(id)) continue;
    auto ba = btkAnalogs->GetItem(analogs[id]->btkidx);
    const auto& av = ba->GetValues();
    Eigen::VectorXd sig(av.rows());
    for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);

    sig = mokka::biomech::notchFilter1D(sig, fs, f0, q, true);
    if (harmonics)
    {
      if (2.0 * f0 < 0.48 * fs) sig = mokka::biomech::notchFilter1D(sig, fs, 2.0 * f0, q, true);
      if (3.0 * f0 < 0.48 * fs) sig = mokka::biomech::notchFilter1D(sig, fs, 3.0 * f0, q, true);
    }
    btk::Analog::Values nv(av.rows(), 1);
    for (int r = 0; r < av.rows(); ++r) nv(r) = sig(r);
    modIds.append(id);
    modVals->append(nv);
  }

  new SetAnalogsValues(acq, modIds, modVals, cmds->acquisitionCommand());
  TOOL_LOG_INFO(QString("Applied %1 Hz notch filter to %2 analog channel(s).").arg(f0).arg(modIds.size()));
  return Success;
}

// ===========================================================================
// 3. Fast EMG Analysis (RMS, iEMG, FFT MDF/MNF, TKEO Burst Detection)
// ===========================================================================

FastEmgAnalysisTool::FastEmgAnalysisTool(QWidget* parent)
: AbstractTool("Fast EMG Analysis", parent)
{}

namespace {
struct EmgRowSummary
{
  QString name;
  mokka::biomech::SpectralMetrics spec;
  int burstCount;
  double activePct;
};
} // namespace

AbstractTool::RunState FastEmgAnalysisTool::run(ToolCommands*, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasAnalogs())
  {
    QMessageBox::information(this->parentWidget(), tr("Fast EMG Analysis"),
                             tr("Load an acquisition with analog/EMG channels first."));
    return Cancel;
  }

  double fs = acq->analogFrequency() > 0 ? acq->analogFrequency() : 1000.0;
  QList<int> selIds = data->explorerSelectedItems(AnalogType);
  const auto& analogs = acq->analogs();
  if (selIds.isEmpty())
  {
    for (auto it = analogs.constBegin(); it != analogs.constEnd(); ++it)
    {
      if (it.value()->label.contains("EMG", Qt::CaseInsensitive) ||
          it.value()->unit.compare("V", Qt::CaseInsensitive) == 0 ||
          it.value()->unit.compare("mV", Qt::CaseInsensitive) == 0)
        selIds.append(it.key());
    }
    if (selIds.isEmpty()) selIds = analogs.keys();
  }

  QDialog dlg(this->parentWidget());
  dlg.setWindowTitle(tr("Fast EMG Analysis (Time, Fatigue Spectrum & Onset/Offset)"));
  dlg.resize(880, 420);
  QVBoxLayout* root = new QVBoxLayout(&dlg);
  root->addWidget(new QLabel(tr("<b>Channel Metrics (Fs = %1 Hz, TKEO burst threshold = quietest 10% baseline + 3 SD)</b>").arg(fs), &dlg));

  QStringList headers;
  headers << tr("Channel") << tr("RMS") << tr("iEMG") << tr("Peak |EMG|")
          << tr("MDF (Hz)") << tr("MNF (Hz)") << tr("Active Bursts") << tr("Active %");
  QTableWidget* table = new QTableWidget(0, headers.size(), &dlg);
  table->setHorizontalHeaderLabels(headers);
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);

  auto btkAnalogs = acq->btkAcquisition()->GetAnalogs();
  QList<EmgRowSummary> rows;

  for (int id : selIds)
  {
    if (!analogs.contains(id)) continue;
    Analog* a = analogs[id];
    auto ba = btkAnalogs->GetItem(a->btkidx);
    const auto& av = ba->GetValues();
    Eigen::VectorXd sig(av.rows());
    for (int r = 0; r < av.rows(); ++r) sig(r) = av(r);

    if (sig.size() > 0)
    {
      double mu = sig.sum() / static_cast<double>(sig.size());
      for (int r = 0; r < sig.size(); ++r) sig(r) -= mu;
    }

    auto spec = mokka::biomech::computeSpectralMetrics(sig, fs);
    auto bursts = mokka::biomech::detectEmgBursts(sig, fs, 0.0, 0.0, 3.0, 30.0, 25.0, true);
    double totalActiveSec = 0.0;
    for (const auto& b : bursts) totalActiveSec += (b.endSec - b.startSec);
    double totalDur = sig.size() / fs;
    double activePct = (totalDur > 0.0) ? (100.0 * totalActiveSec / totalDur) : 0.0;

    int row = table->rowCount();
    table->insertRow(row);
    table->setItem(row, 0, new QTableWidgetItem(a->label));
    table->setItem(row, 1, new QTableWidgetItem(QString::number(spec.rms, 'g', 4)));
    table->setItem(row, 2, new QTableWidgetItem(QString::number(spec.iemg, 'g', 4)));
    table->setItem(row, 3, new QTableWidgetItem(QString::number(spec.peakAbs, 'g', 4)));
    table->setItem(row, 4, new QTableWidgetItem(QString::number(spec.medianFreqHz, 'f', 1)));
    table->setItem(row, 5, new QTableWidgetItem(QString::number(spec.meanFreqHz, 'f', 1)));
    table->setItem(row, 6, new QTableWidgetItem(QString::number(static_cast<int>(bursts.size()))));
    table->setItem(row, 7, new QTableWidgetItem(QString::number(activePct, 'f', 1) + "%"));

    EmgRowSummary rs;
    rs.name = a->label;
    rs.spec = spec;
    rs.burstCount = static_cast<int>(bursts.size());
    rs.activePct = activePct;
    rows.append(rs);
  }
  root->addWidget(table, 1);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
  QPushButton* exportBtn = bbox->addButton(tr("Export CSV..."), QDialogButtonBox::ActionRole);
  root->addWidget(bbox);
  QObject::connect(bbox, SIGNAL(rejected()), &dlg, SLOT(reject()));
  QObject::connect(exportBtn, &QPushButton::clicked, &dlg, [&dlg, &rows]() {
    QString path = QFileDialog::getSaveFileName(&dlg, QObject::tr("Export EMG Metrics"),
                                                "emg_analysis.csv", QObject::tr("CSV (*.csv)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
    QTextStream out(&f);
    out << "Channel,RMS,iEMG,PeakAbs,MDF_Hz,MNF_Hz,BurstCount,ActivePct\n";
    for (const auto& r : rows)
    {
      out << r.name << "," << r.spec.rms << "," << r.spec.iemg << "," << r.spec.peakAbs << ","
          << r.spec.medianFreqHz << "," << r.spec.meanFreqHz << ","
          << r.burstCount << "," << r.activePct << "\n";
    }
  });

  dlg.exec();
  return Cancel;
}

// ===========================================================================
// 4. Force Plate & Balance COP Report
// ===========================================================================

ForceBalanceReportTool::ForceBalanceReportTool(QWidget* parent)
: AbstractTool("Force Plate & Balance COP Report", parent)
{}

AbstractTool::RunState ForceBalanceReportTool::run(ToolCommands*, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq) return Cancel;
  auto plates = mokka::bridge::extractForcePlates(acq);
  if (plates.empty())
  {
    QMessageBox::information(this->parentWidget(), tr("Force Plate & Balance Report"),
                             tr("No force plates detected in this acquisition."));
    return Cancel;
  }

  double fs = acq->analogFrequency() > 0 ? acq->analogFrequency()
                                         : (acq->pointFrequency() > 0 ? acq->pointFrequency() : 100.0);
  double coordScale = acq->pointUnit(Point::Marker).compare("m", Qt::CaseInsensitive) == 0 ? 1.0 : 0.001;

  QDialog dlg(this->parentWidget());
  dlg.setWindowTitle(tr("Force Plate GRF & Posturography / COP Balance Report"));
  dlg.resize(920, 320);
  QVBoxLayout* root = new QVBoxLayout(&dlg);

  QStringList headers;
  headers << tr("Force Plate") << tr("Peak Vert GRF (N)") << tr("Vert Impulse (N*s)")
          << tr("Loading Rate (N/s)") << tr("COP Path (mm)") << tr("COP Velocity (mm/s)")
          << tr("COP Range Ax1 (mm)") << tr("COP Range Ax2 (mm)") << tr("95% Ellipse Area (mm^2)");
  QTableWidget* table = new QTableWidget(static_cast<int>(plates.size()), headers.size(), &dlg);
  table->setHorizontalHeaderLabels(headers);
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);

  std::vector<mokka::biomech::ForceBalanceMetrics> metricsList;
  for (int i = 0; i < static_cast<int>(plates.size()); ++i)
  {
    auto m = mokka::biomech::computeForceBalanceMetrics(plates[static_cast<size_t>(i)], fs, 15.0, -1, coordScale);
    metricsList.push_back(m);
    table->setItem(i, 0, new QTableWidgetItem(tr("Plate #%1").arg(i + 1)));
    table->setItem(i, 1, new QTableWidgetItem(QString::number(m.peakVerticalForceN, 'f', 1)));
    table->setItem(i, 2, new QTableWidgetItem(QString::number(m.verticalImpulseNs, 'f', 2)));
    table->setItem(i, 3, new QTableWidgetItem(QString::number(m.maxLoadingRateNps, 'f', 1)));
    table->setItem(i, 4, new QTableWidgetItem(QString::number(m.copPathLengthM * 1000.0, 'f', 1)));
    table->setItem(i, 5, new QTableWidgetItem(QString::number(m.meanCopVelocityMps * 1000.0, 'f', 1)));
    table->setItem(i, 6, new QTableWidgetItem(QString::number(m.copRangeAxis1M * 1000.0, 'f', 2)));
    table->setItem(i, 7, new QTableWidgetItem(QString::number(m.copRangeAxis2M * 1000.0, 'f', 2)));
    table->setItem(i, 8, new QTableWidgetItem(QString::number(m.swayArea95EllipseM2 * 1e6, 'f', 1)));
  }
  root->addWidget(table, 1);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
  QPushButton* exportBtn = bbox->addButton(tr("Export CSV..."), QDialogButtonBox::ActionRole);
  root->addWidget(bbox);
  QObject::connect(bbox, SIGNAL(rejected()), &dlg, SLOT(reject()));
  QObject::connect(exportBtn, &QPushButton::clicked, &dlg, [&dlg, &metricsList]() {
    QString path = QFileDialog::getSaveFileName(&dlg, QObject::tr("Export Force Plate Report"),
                                                "force_balance_report.csv", QObject::tr("CSV (*.csv)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return;
    QTextStream out(&f);
    out << "ForcePlate,PeakVertGRF_N,VerticalImpulse_Ns,MaxLoadingRate_Nps,COP_Path_mm,COP_Vel_mm_s,COP_Range1_mm,COP_Range2_mm,SwayArea95_mm2\n";
    for (size_t i = 0; i < metricsList.size(); ++i)
    {
      const auto& m = metricsList[i];
      out << "Plate_" << (i + 1) << "," << m.peakVerticalForceN << "," << m.verticalImpulseNs << ","
          << m.maxLoadingRateNps << "," << (m.copPathLengthM * 1000.0) << "," << (m.meanCopVelocityMps * 1000.0) << ","
          << (m.copRangeAxis1M * 1000.0) << "," << (m.copRangeAxis2M * 1000.0) << "," << (m.swayArea95EllipseM2 * 1e6) << "\n";
    }
  });

  dlg.exec();
  return Cancel;
}
