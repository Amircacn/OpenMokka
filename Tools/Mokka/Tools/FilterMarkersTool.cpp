#include "FilterMarkersTool.h"
#include "../Acquisition.h"
#include "../UndoCommands.h"
#include "Biomech/SignalProcessing.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

void FilterMarkersTool::RegisterTool(ToolsManager* manager)
{
  manager->addMarkerTool(tr("Filter && Despike Trajectories..."), ToolFactory<FilterMarkersTool>);
}

FilterMarkersTool::FilterMarkersTool(QWidget* parent)
: AbstractTool("Filter & Despike Trajectories", parent)
{}

AbstractTool::RunState FilterMarkersTool::run(ToolCommands* cmds, ToolsData* const data)
{
  Acquisition* acq = data->acquisition();
  if (!acq || !acq->hasPoints())
  {
    QMessageBox::information(this->parentWidget(), tr("Filter Trajectories"),
                             tr("Load an acquisition with 3D markers first."));
    return Cancel;
  }

  QList<int> pre = data->explorerSelectedItems(MarkerType);
  FilterMarkersDialog dlg(acq, pre, this->parentWidget());
  if (dlg.exec() != QDialog::Accepted)
    return Cancel;

  QList<int> ids = dlg.selectedMarkerIds();
  if (ids.isEmpty())
    return Cancel;

  double fs = acq->pointFrequency();
  if (fs <= 0.0) fs = 100.0;

  const auto& pts = acq->points();
  auto btkPts = acq->btkAcquisition()->GetPoints();

  QList<int> modIds;
  QSharedPointer<QList<btk::Point::Values>> modVals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> modRess(new QList<btk::Point::Residuals>());

  for (int id : ids)
  {
    if (!pts.contains(id)) continue;
    auto bp = btkPts->GetItem(pts[id]->btkidx);
    const auto& pv = bp->GetValues();
    const auto& pr = bp->GetResiduals();

    Eigen::Matrix<double, Eigen::Dynamic, 3> coords(pv.rows(), 3);
    Eigen::VectorXd res(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      coords(r, 0) = pv(r, 0);
      coords(r, 1) = pv(r, 1);
      coords(r, 2) = pv(r, 2);
      res(r) = pr(r);
    }

    if (dlg.useDespike())
      mokka::biomech::despikeTrajectory(coords, res, dlg.despikeSigma(), std::max(1, dlg.despikeWindow() / 2));
    if (dlg.useButterworth())
      coords = mokka::biomech::butterworthTrajectory(coords, res, fs, dlg.butterworthCutoff(), dlg.butterworthOrder(), true);
    if (dlg.useSavGol())
      coords = mokka::biomech::savitzkyGolayTrajectory(coords, res, dlg.savGolWindow(), 3);

    btk::Point::Values nv(pv.rows(), 3);
    btk::Point::Residuals nr(pr.rows());
    for (int r = 0; r < pv.rows(); ++r)
    {
      nv(r, 0) = coords(r, 0);
      nv(r, 1) = coords(r, 1);
      nv(r, 2) = coords(r, 2);
      nr(r) = res(r);
    }
    modIds.append(id);
    modVals->append(nv);
    modRess->append(nr);
  }

  if (modIds.isEmpty()) return Cancel;
  new SetPointsValues(acq, modIds, modVals, modRess, cmds->acquisitionCommand());
  TOOL_LOG_INFO(QString("Filtered %1 marker trajectory(ies).").arg(modIds.size()));
  return Success;
}

// ---------------------------------------------------------------------------

FilterMarkersDialog::FilterMarkersDialog(Acquisition* acq, const QList<int>& preselected, QWidget* parent)
: QDialog(parent)
{
  this->setWindowTitle(tr("Filter & Despike 3D Marker Trajectories"));
  this->resize(560, 520);

  QVBoxLayout* root = new QVBoxLayout(this);

  QGroupBox* listGroup = new QGroupBox(tr("Target Markers"), this);
  QVBoxLayout* listLay = new QVBoxLayout(listGroup);
  this->mp_MarkerList = new QListWidget(listGroup);
  const auto& pts = acq->points();
  bool selectAllByDefault = preselected.isEmpty();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
      continue;
    QListWidgetItem* item = new QListWidgetItem(p->label, this->mp_MarkerList);
    item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
    bool chk = selectAllByDefault || preselected.contains(it.key());
    item->setCheckState(chk ? Qt::Checked : Qt::Unchecked);
    item->setData(Qt::UserRole, it.key());
  }
  listLay->addWidget(this->mp_MarkerList, 1);
  QHBoxLayout* selBtns = new QHBoxLayout();
  QPushButton* allBtn = new QPushButton(tr("Select All"), listGroup);
  QPushButton* noneBtn = new QPushButton(tr("Select None"), listGroup);
  selBtns->addWidget(allBtn);
  selBtns->addWidget(noneBtn);
  selBtns->addStretch(1);
  listLay->addLayout(selBtns);
  root->addWidget(listGroup, 1);

  QGroupBox* pipeGroup = new QGroupBox(tr("Processing Pipeline (Segment-Aware around Occluded Frames)"), this);
  QFormLayout* form = new QFormLayout(pipeGroup);

  this->mp_DespikeCheck = new QCheckBox(tr("MAD Outlier Spike Removal"), pipeGroup);
  this->mp_DespikeCheck->setChecked(true);
  QHBoxLayout* despRow = new QHBoxLayout();
  this->mp_DespikeWinSpin = new QSpinBox(pipeGroup);
  this->mp_DespikeWinSpin->setRange(3, 51);
  this->mp_DespikeWinSpin->setSingleStep(2);
  this->mp_DespikeWinSpin->setValue(9);
  this->mp_DespikeSigmaSpin = new QDoubleSpinBox(pipeGroup);
  this->mp_DespikeSigmaSpin->setRange(1.5, 15.0);
  this->mp_DespikeSigmaSpin->setValue(4.0);
  despRow->addWidget(new QLabel(tr("Window:")));
  despRow->addWidget(this->mp_DespikeWinSpin);
  despRow->addWidget(new QLabel(tr("Threshold (sigma):")));
  despRow->addWidget(this->mp_DespikeSigmaSpin);
  form->addRow(this->mp_DespikeCheck, despRow);

  this->mp_ButterCheck = new QCheckBox(tr("Zero-Lag Butterworth Low-Pass"), pipeGroup);
  this->mp_ButterCheck->setChecked(true);
  QHBoxLayout* butRow = new QHBoxLayout();
  this->mp_ButterCutoffSpin = new QDoubleSpinBox(pipeGroup);
  double fs = acq->pointFrequency() > 0 ? acq->pointFrequency() : 100.0;
  this->mp_ButterCutoffSpin->setRange(0.5, std::max(1.0, fs * 0.45));
  this->mp_ButterCutoffSpin->setValue(std::min(6.0, fs * 0.4));
  this->mp_ButterCutoffSpin->setSuffix(" Hz");
  this->mp_ButterOrderCombo = new QComboBox(pipeGroup);
  this->mp_ButterOrderCombo->addItem("2nd order (zero-lag 4th eff.)", 2);
  this->mp_ButterOrderCombo->addItem("4th order", 4);
  butRow->addWidget(new QLabel(tr("Cutoff:")));
  butRow->addWidget(this->mp_ButterCutoffSpin);
  butRow->addWidget(this->mp_ButterOrderCombo);
  form->addRow(this->mp_ButterCheck, butRow);

  this->mp_SavGolCheck = new QCheckBox(tr("Savitzky-Golay Polynomial Smoother (cubic)"), pipeGroup);
  this->mp_SavGolCheck->setChecked(false);
  QHBoxLayout* sgRow = new QHBoxLayout();
  this->mp_SavGolWinSpin = new QSpinBox(pipeGroup);
  this->mp_SavGolWinSpin->setRange(5, 51);
  this->mp_SavGolWinSpin->setSingleStep(2);
  this->mp_SavGolWinSpin->setValue(9);
  sgRow->addWidget(new QLabel(tr("Window (odd):")));
  sgRow->addWidget(this->mp_SavGolWinSpin);
  form->addRow(this->mp_SavGolCheck, sgRow);

  root->addWidget(pipeGroup);

  QDialogButtonBox* bbox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  root->addWidget(bbox);

  connect(allBtn, SIGNAL(clicked()), this, SLOT(selectAll()));
  connect(noneBtn, SIGNAL(clicked()), this, SLOT(selectNone()));
  connect(bbox, SIGNAL(accepted()), this, SLOT(accept()));
  connect(bbox, SIGNAL(rejected()), this, SLOT(reject()));
}

void FilterMarkersDialog::selectAll()
{
  for (int i = 0; i < this->mp_MarkerList->count(); ++i)
    this->mp_MarkerList->item(i)->setCheckState(Qt::Checked);
}

void FilterMarkersDialog::selectNone()
{
  for (int i = 0; i < this->mp_MarkerList->count(); ++i)
    this->mp_MarkerList->item(i)->setCheckState(Qt::Unchecked);
}

QList<int> FilterMarkersDialog::selectedMarkerIds() const
{
  QList<int> ids;
  for (int i = 0; i < this->mp_MarkerList->count(); ++i)
    if (this->mp_MarkerList->item(i)->checkState() == Qt::Checked)
      ids.append(this->mp_MarkerList->item(i)->data(Qt::UserRole).toInt());
  return ids;
}

bool FilterMarkersDialog::useDespike() const { return this->mp_DespikeCheck->isChecked(); }
int FilterMarkersDialog::despikeWindow() const { return this->mp_DespikeWinSpin->value(); }
double FilterMarkersDialog::despikeSigma() const { return this->mp_DespikeSigmaSpin->value(); }
bool FilterMarkersDialog::useButterworth() const { return this->mp_ButterCheck->isChecked(); }
double FilterMarkersDialog::butterworthCutoff() const { return this->mp_ButterCutoffSpin->value(); }
int FilterMarkersDialog::butterworthOrder() const { return this->mp_ButterOrderCombo->currentData().toInt(); }
bool FilterMarkersDialog::useSavGol() const { return this->mp_SavGolCheck->isChecked(); }
int FilterMarkersDialog::savGolWindow() const { return this->mp_SavGolWinSpin->value(); }
