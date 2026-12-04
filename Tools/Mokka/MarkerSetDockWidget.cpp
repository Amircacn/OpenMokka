#include "MarkerSetDockWidget.h"
#include "Acquisition.h"
#include "Model.h"
#include "TimeEventControlerWidget.h"
#include "UndoCommands.h"
#include "LoggerMessage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

MarkerSetDockWidget::MarkerSetDockWidget(QWidget* parent)
: QDockWidget(tr("Marker Set & Labeling (Quick ID)"), parent),
  mp_Acquisition(0),
  mp_Model(0),
  mp_TimeControler(0)
{
  this->setObjectName("MarkerSetDockWidget");
  this->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
  this->buildUi();
  this->setEnabled(false);
}

void MarkerSetDockWidget::buildUi()
{
  QScrollArea* scroll = new QScrollArea(this);
  scroll->setWidgetResizable(true);
  QWidget* container = new QWidget(scroll);
  QVBoxLayout* root = new QVBoxLayout(container);
  root->setContentsMargins(6, 6, 6, 6);
  root->setSpacing(6);

  // 1. MarkerSet Presets + New / Load / Save
  QGroupBox* setGrp = new QGroupBox(tr("1. Marker Set Template"), container);
  QVBoxLayout* sLay = new QVBoxLayout(setGrp);
  sLay->setSpacing(4);

  this->mp_PresetCombo = new QComboBox(setGrp);
  const auto presets = mokka::biomech::MarkerSetDefinition::builtinPresets();
  for (const auto& p : presets)
    this->mp_PresetCombo->addItem(p.name);
  sLay->addWidget(this->mp_PresetCombo);

  QHBoxLayout* fileBtns = new QHBoxLayout();
  QPushButton* newBtn = new QPushButton(tr("+ New Marker Set"), setGrp);
  newBtn->setStyleSheet("font-weight: bold; color: #0b5394;");
  QPushButton* loadBtn = new QPushButton(tr("Load..."), setGrp);
  QPushButton* saveBtn = new QPushButton(tr("Save .mset"), setGrp);
  QPushButton* capBtn = new QPushButton(tr("From C3D"), setGrp);
  fileBtns->addWidget(newBtn);
  fileBtns->addWidget(loadBtn);
  fileBtns->addWidget(saveBtn);
  fileBtns->addWidget(capBtn);
  sLay->addLayout(fileBtns);

  this->mp_SetTitleLabel = new QLabel(setGrp);
  this->mp_SetTitleLabel->setWordWrap(true);
  sLay->addWidget(this->mp_SetTitleLabel);

  // Simple Builder row: add custom marker names quickly
  QHBoxLayout* addRow = new QHBoxLayout();
  this->mp_AddMarkersEdit = new QLineEdit(setGrp);
  this->mp_AddMarkersEdit->setPlaceholderText(tr("Type marker name(s): e.g. LASI, RASI, LKNE"));
  this->mp_SideColorCombo = new QComboBox(setGrp);
  this->mp_SideColorCombo->addItem(tr("Left (Blue)"), "#ff46b9ff");
  this->mp_SideColorCombo->addItem(tr("Right (Red)"), "#ffff695f");
  this->mp_SideColorCombo->addItem(tr("Pelvis (Gold)"), "#ffe6be32");
  this->mp_SideColorCombo->addItem(tr("Trunk (Green)"), "#ff8ce182");
  QPushButton* addMarkerBtn = new QPushButton(tr("+ Add"), setGrp);
  QPushButton* remMarkerBtn = new QPushButton(tr("- Del"), setGrp);
  addRow->addWidget(this->mp_AddMarkersEdit, 1);
  addRow->addWidget(this->mp_SideColorCombo);
  addRow->addWidget(addMarkerBtn);
  addRow->addWidget(remMarkerBtn);
  sLay->addLayout(addRow);

  // Quick ID toggle: clicking a 3D marker assigns the selected label & advances!
  this->mp_QuickIdCheck = new QCheckBox(
      tr("Quick ID Mode: click a marker in 3D view to label & auto-advance"), setGrp);
  this->mp_QuickIdCheck->setStyleSheet("font-weight: bold; color: #1b6d32;");
  sLay->addWidget(this->mp_QuickIdCheck);

  this->mp_ExpectedTable = new QTableWidget(0, 3, setGrp);
  this->mp_ExpectedTable->setHorizontalHeaderLabels(QStringList() << tr("Label") << tr("Segment") << tr("Status"));
  this->mp_ExpectedTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  this->mp_ExpectedTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  this->mp_ExpectedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  this->mp_ExpectedTable->setSelectionMode(QAbstractItemView::SingleSelection);
  this->mp_ExpectedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  this->mp_ExpectedTable->setMinimumHeight(140);
  sLay->addWidget(this->mp_ExpectedTable);

  QHBoxLayout* applyRow = new QHBoxLayout();
  QPushButton* applyBtn = new QPushButton(tr("Apply Colors && Build 3D Segments"), setGrp);
  QPushButton* linkBtn = new QPushButton(tr("Link 2 Selected Markers"), setGrp);
  applyRow->addWidget(applyBtn);
  applyRow->addWidget(linkBtn);
  sLay->addLayout(applyRow);
  root->addWidget(setGrp, 1);

  // 2. Raw C3D Trajectories & Repair
  QGroupBox* rawGrp = new QGroupBox(tr("2. C3D Markers (Double-click row to assign active label)"), container);
  QVBoxLayout* rLay = new QVBoxLayout(rawGrp);
  rLay->setSpacing(4);

  this->mp_C3dTable = new QTableWidget(0, 4, rawGrp);
  this->mp_C3dTable->setHorizontalHeaderLabels(QStringList() << tr("Label") << tr("Type") << tr("Valid %") << tr("Gaps"));
  this->mp_C3dTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  this->mp_C3dTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
  this->mp_C3dTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  this->mp_C3dTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
  this->mp_C3dTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  this->mp_C3dTable->setMinimumHeight(130);
  rLay->addWidget(this->mp_C3dTable);

  QHBoxLayout* actRow1 = new QHBoxLayout();
  QPushButton* assignBtn = new QPushButton(tr("Assign Label"), rawGrp);
  QPushButton* virtBtn = new QPushButton(tr("Toggle Virtual"), rawGrp);
  QPushButton* autoBtn = new QPushButton(tr("Auto-ID Unlabeled"), rawGrp);
  actRow1->addWidget(assignBtn);
  actRow1->addWidget(virtBtn);
  actRow1->addWidget(autoBtn);
  rLay->addLayout(actRow1);

  QHBoxLayout* swapRow = new QHBoxLayout();
  this->mp_SwapStartSpin = new QSpinBox(rawGrp);
  this->mp_SwapEndSpin = new QSpinBox(rawGrp);
  QPushButton* swapBtn = new QPushButton(tr("Swap 2 in Range"), rawGrp);
  QPushButton* stitchBtn = new QPushButton(tr("Stitch 2"), rawGrp);
  swapRow->addWidget(this->mp_SwapStartSpin);
  swapRow->addWidget(new QLabel("-"));
  swapRow->addWidget(this->mp_SwapEndSpin);
  swapRow->addWidget(swapBtn);
  swapRow->addWidget(stitchBtn);
  rLay->addLayout(swapRow);

  QPushButton* saveC3dBtn = new QPushButton(tr("Save Clean C3D..."), rawGrp);
  saveC3dBtn->setStyleSheet("font-weight: bold; padding: 4px;");
  rLay->addWidget(saveC3dBtn);
  root->addWidget(rawGrp, 1);

  scroll->setWidget(container);
  this->setWidget(scroll);

  connect(this->mp_PresetCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(onPresetChanged(int)));
  connect(newBtn, SIGNAL(clicked()), this, SLOT(onNewMarkerSet()));
  connect(loadBtn, SIGNAL(clicked()), this, SLOT(onLoadMarkerSet()));
  connect(saveBtn, SIGNAL(clicked()), this, SLOT(onSaveMarkerSet()));
  connect(capBtn, SIGNAL(clicked()), this, SLOT(onCaptureFromC3D()));
  connect(addMarkerBtn, SIGNAL(clicked()), this, SLOT(onAddMarkerNames()));
  connect(this->mp_AddMarkersEdit, SIGNAL(returnPressed()), this, SLOT(onAddMarkerNames()));
  connect(remMarkerBtn, SIGNAL(clicked()), this, SLOT(onRemoveExpectedMarker()));
  connect(assignBtn, SIGNAL(clicked()), this, SLOT(onAssignSelected()));
  connect(applyBtn, SIGNAL(clicked()), this, SLOT(onApplyColorsAndSegments()));
  connect(linkBtn, SIGNAL(clicked()), this, SLOT(onLinkSelectedMarkers()));
  connect(swapBtn, SIGNAL(clicked()), this, SLOT(onSwapTwoMarkers()));
  connect(stitchBtn, SIGNAL(clicked()), this, SLOT(onStitchTwoMarkers()));
  connect(virtBtn, SIGNAL(clicked()), this, SLOT(onToggleVirtual()));
  connect(autoBtn, SIGNAL(clicked()), this, SLOT(onAutoMatchUnlabeled()));
  connect(this->mp_C3dTable, SIGNAL(cellDoubleClicked(int, int)), this, SLOT(onC3dRowDoubleClicked(int, int)));
  connect(saveC3dBtn, SIGNAL(clicked()), this, SIGNAL(saveCleanC3dRequested()));

  if (!presets.isEmpty())
    this->m_MarkerSet = presets[0];
  this->refreshExpectedTable();
}

void MarkerSetDockWidget::setAcquisition(Acquisition* acq)
{
  if (this->mp_Acquisition == acq) return;
  if (this->mp_Acquisition) disconnect(this->mp_Acquisition, 0, this, 0);
  this->mp_Acquisition = acq;
  if (acq)
  {
    connect(acq, SIGNAL(pointsValuesChanged(QVector<int>)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointsRemoved(QList<int>, QList<Point*>)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointsInserted(QList<int>, QList<Point*>)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointLabelChanged(int, QString)), this, SLOT(refreshAll()));
    connect(acq, SIGNAL(pointTypeChanged(int, Point::Type)), this, SLOT(refreshAll()));
  }
}

void MarkerSetDockWidget::setModel(Model* model)
{
  this->mp_Model = model;
}

void MarkerSetDockWidget::setTimeEventControler(TimeEventControlerWidget* tec)
{
  this->mp_TimeControler = tec;
}

void MarkerSetDockWidget::refreshAll()
{
  bool ready = (this->mp_Acquisition && this->mp_Acquisition->hasPoints());
  this->setEnabled(ready);
  if (ready)
  {
    int ff = this->mp_Acquisition->firstFrame();
    int lf = this->mp_Acquisition->lastFrame();
    this->mp_SwapStartSpin->setRange(ff, lf);
    this->mp_SwapEndSpin->setRange(ff, lf);
    if (this->mp_SwapEndSpin->value() < ff)
    {
      this->mp_SwapStartSpin->setValue(ff);
      this->mp_SwapEndSpin->setValue(lf);
    }
  }
  this->refreshExpectedTable();
  this->refreshC3dTable();
}

void MarkerSetDockWidget::setSelectedAcquisitionMarkers(const QList<int>& ids)
{
  this->m_SelectedC3dIds = ids;
}

int MarkerSetDockWidget::findMarkerIdByName(Acquisition* acq, const QString& name)
{
  if (!acq) return -1;
  const auto& pts = acq->points();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    if (it.value()->label.compare(name, Qt::CaseInsensitive) == 0)
      return it.key();
  }
  return -1;
}

QList<int> MarkerSetDockWidget::selectedC3dMarkerIds() const
{
  QList<int> ids;
  const auto ranges = this->mp_C3dTable->selectedRanges();
  for (const auto& r : ranges)
  {
    for (int row = r.topRow(); row <= r.bottomRow(); ++row)
    {
      QTableWidgetItem* it = this->mp_C3dTable->item(row, 0);
      if (it)
      {
        int id = it->data(Qt::UserRole).toInt();
        if (!ids.contains(id)) ids.append(id);
      }
    }
  }
  if (ids.isEmpty())
    ids = this->m_SelectedC3dIds;
  return ids;
}

bool MarkerSetDockWidget::assignExpectedRowToMarkerId(int expectedRow, int acqPointId)
{
  if (!this->mp_Acquisition || expectedRow < 0 || expectedRow >= this->m_MarkerSet.markers.size())
    return false;
  if (!this->mp_Acquisition->points().contains(acqPointId))
    return false;

  const auto& mdef = this->m_MarkerSet.markers[expectedRow];
  QUndoCommand* cmd = new QUndoCommand(tr("Assign Marker Label %1").arg(mdef.label));
  new EditPointLabel(this->mp_Acquisition, acqPointId, mdef.label, cmd);
  if (mdef.color.isValid())
    new EditMarkersColor(this->mp_Acquisition, QVector<int>() << acqPointId, mdef.color, cmd);
  emit pushAcquisitionUndoCommand(cmd);
  LOG_INFO(tr("Assigned label '%1' to marker #%2.").arg(mdef.label).arg(acqPointId));
  return true;
}

void MarkerSetDockWidget::onMarkerPickedIn3D(int pointId)
{
  if (!this->isVisible() || !this->mp_QuickIdCheck->isChecked() || !this->mp_Acquisition)
    return;

  int row = this->mp_ExpectedTable->currentRow();
  if (row < 0 && this->mp_ExpectedTable->rowCount() > 0)
    row = 0;
  if (this->assignExpectedRowToMarkerId(row, pointId))
  {
    int nextRow = row + 1;
    while (nextRow < this->m_MarkerSet.markers.size() &&
           findMarkerIdByName(this->mp_Acquisition, this->m_MarkerSet.markers[nextRow].label) >= 0)
    {
      ++nextRow;
    }
    if (nextRow < this->mp_ExpectedTable->rowCount())
      this->mp_ExpectedTable->selectRow(nextRow);
  }
}

void MarkerSetDockWidget::onC3dRowDoubleClicked(int row, int)
{
  QTableWidgetItem* it = this->mp_C3dTable->item(row, 0);
  if (!it) return;
  int ptId = it->data(Qt::UserRole).toInt();
  int expRow = this->mp_ExpectedTable->currentRow();
  if (expRow < 0 && this->mp_ExpectedTable->rowCount() > 0)
    expRow = 0;
  if (this->assignExpectedRowToMarkerId(expRow, ptId))
  {
    int nextRow = expRow + 1;
    if (nextRow < this->mp_ExpectedTable->rowCount())
      this->mp_ExpectedTable->selectRow(nextRow);
  }
}

void MarkerSetDockWidget::onPresetChanged(int index)
{
  const auto presets = mokka::biomech::MarkerSetDefinition::builtinPresets();
  if (index >= 0 && index < presets.size())
  {
    this->m_MarkerSet = presets[index];
    this->refreshExpectedTable();
  }
}

void MarkerSetDockWidget::onNewMarkerSet()
{
  bool ok = false;
  QString name = QInputDialog::getText(this, tr("New Marker Set"),
                                       tr("Enter name for the new Marker Set:"),
                                       QLineEdit::Normal, tr("MyMarkerSet"), &ok);
  if (!ok || name.trimmed().isEmpty()) return;

  this->m_MarkerSet = mokka::biomech::MarkerSetDefinition();
  this->m_MarkerSet.name = name.trimmed();
  this->m_MarkerSet.description = "Custom user MarkerSet";
  this->mp_QuickIdCheck->setChecked(true);
  this->refreshExpectedTable();
  this->mp_AddMarkersEdit->setFocus();
}

void MarkerSetDockWidget::onAddMarkerNames()
{
  QString raw = this->mp_AddMarkersEdit->text().trimmed();
  if (raw.isEmpty()) return;

  QStringList tokens = raw.split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts);
  QString segName = this->mp_SideColorCombo->currentText().section(' ', 0, 0);
  QColor col(this->mp_SideColorCombo->currentData().toString());
  if (!col.isValid()) col = QColor("#ff46b9ff");

  for (const QString& tok : tokens)
  {
    bool dup = false;
    for (const auto& existing : this->m_MarkerSet.markers)
    {
      if (existing.label.compare(tok, Qt::CaseInsensitive) == 0)
      {
        dup = true;
        break;
      }
    }
    if (dup) continue;

    mokka::biomech::MarkerSpec m;
    m.label = tok;
    m.segment = segName;
    m.side = (segName == "Left" || segName == "Right") ? segName : "Center";
    m.color = col;
    m.radius = 6.0;
    this->m_MarkerSet.markers.append(m);
  }

  this->mp_AddMarkersEdit->clear();
  this->refreshExpectedTable();
  if (this->mp_ExpectedTable->currentRow() < 0 && this->mp_ExpectedTable->rowCount() > 0)
    this->mp_ExpectedTable->selectRow(0);
}

void MarkerSetDockWidget::onRemoveExpectedMarker()
{
  int row = this->mp_ExpectedTable->currentRow();
  if (row >= 0 && row < this->m_MarkerSet.markers.size())
  {
    this->m_MarkerSet.markers.removeAt(row);
    this->refreshExpectedTable();
  }
}

void MarkerSetDockWidget::onLoadMarkerSet()
{
  QString path = QFileDialog::getOpenFileName(
      this, tr("Load Marker Set"), QString(),
      tr("Marker Sets (*.mset *.vsk *.vst *.mvc *.mars);;All Files (*.*)"));
  if (path.isEmpty()) return;

  mokka::biomech::MarkerSetDefinition loaded;
  QString err;
  if (!mokka::biomech::MarkerSetDefinition::loadFromFile(path, loaded, &err))
  {
    QMessageBox::warning(this, tr("Load Failed"), err);
    return;
  }
  this->m_MarkerSet = loaded;
  this->refreshExpectedTable();
}

void MarkerSetDockWidget::onSaveMarkerSet()
{
  QString defaultName = (this->m_MarkerSet.name.isEmpty() ? "CustomMarkerSet" : this->m_MarkerSet.name) + ".mset";
  QString path = QFileDialog::getSaveFileName(
      this, tr("Save Marker Set"), defaultName, tr("OpenMokka MarkerSet (*.mset)"));
  if (path.isEmpty()) return;

  QString err;
  if (!this->m_MarkerSet.saveToJsonFile(path, &err))
  {
    QMessageBox::warning(this, tr("Save Failed"), err);
    return;
  }
  LOG_INFO(tr("Saved MarkerSet '%1' to %2").arg(this->m_MarkerSet.name, path));
}

void MarkerSetDockWidget::onCaptureFromC3D()
{
  if (!this->mp_Acquisition) return;
  bool ok = false;
  QString name = QInputDialog::getText(this, tr("Capture MarkerSet from C3D"),
                                       tr("MarkerSet Name:"), QLineEdit::Normal, tr("C3D_Template"), &ok);
  if (!ok || name.trimmed().isEmpty()) return;

  mokka::biomech::MarkerSetDefinition def;
  def.name = name.trimmed();
  const auto& pts = this->mp_Acquisition->points();
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
      continue;
    mokka::biomech::MarkerSpec m;
    m.label = p->label;
    m.isVirtual = (p->type != Point::Marker);
    m.color = p->color;
    m.radius = p->radius;
    def.markers.append(m);
  }
  if (this->mp_Model)
  {
    const auto& segs = this->mp_Model->segments();
    for (auto it = segs.constBegin(); it != segs.constEnd(); ++it)
    {
      Segment* s = it.value();
      mokka::biomech::SegmentSpec sd;
      sd.label = s->label;
      sd.color = s->color;
      for (const Pair& lk : s->links)
      {
        int id0 = lk.GetIds()[0], id1 = lk.GetIds()[1];
        if (pts.contains(id0) && pts.contains(id1))
        {
          QString la = pts[id0]->label, lb = pts[id1]->label;
          sd.links.append(qMakePair(la, lb));
          if (!sd.markerLabels.contains(la)) sd.markerLabels.append(la);
          if (!sd.markerLabels.contains(lb)) sd.markerLabels.append(lb);
        }
      }
      def.segments.append(sd);
    }
  }
  this->m_MarkerSet = def;
  this->refreshExpectedTable();
}

void MarkerSetDockWidget::onAssignSelected()
{
  QList<int> c3dIds = this->selectedC3dMarkerIds();
  if (c3dIds.size() != 1)
  {
    QMessageBox::information(this, tr("Assign Label"), tr("Select 1 C3D marker (in lower table or 3D view) and 1 MarkerSet label above."));
    return;
  }
  int expRow = this->mp_ExpectedTable->currentRow();
  if (expRow < 0)
  {
    bool ok = false;
    QString lbl = QInputDialog::getText(this, tr("Rename Marker"), tr("New label:"), QLineEdit::Normal,
                                        this->mp_Acquisition->pointLabel(c3dIds.first()), &ok);
    if (!ok || lbl.trimmed().isEmpty()) return;
    emit pushAcquisitionUndoCommand(new EditPointLabel(this->mp_Acquisition, c3dIds.first(), lbl.trimmed()));
    return;
  }
  if (this->assignExpectedRowToMarkerId(expRow, c3dIds.first()) && expRow + 1 < this->mp_ExpectedTable->rowCount())
    this->mp_ExpectedTable->selectRow(expRow + 1);
}

void MarkerSetDockWidget::onApplyColorsAndSegments()
{
  if (!this->mp_Acquisition) return;
  const auto& pts = this->mp_Acquisition->points();
  QUndoCommand* acqCmd = new QUndoCommand(tr("Apply MarkerSet Colors"));
  int changedColors = 0;
  for (const auto& m : this->m_MarkerSet.markers)
  {
    int id = findMarkerIdByName(this->mp_Acquisition, m.label);
    if (id < 0) continue;
    if (m.color.isValid())
    {
      new EditMarkersColor(this->mp_Acquisition, QVector<int>() << id, m.color, acqCmd);
      ++changedColors;
    }
    Point::Type t = m.isVirtual ? Point::VirtualMarker : Point::Marker;
    if (pts[id]->type != t)
      new EditPointType(this->mp_Acquisition, id, t, acqCmd);
  }
  if (acqCmd->childCount() > 0)
    emit pushAcquisitionUndoCommand(acqCmd);
  else
    delete acqCmd;

  int segCreated = 0;
  if (this->mp_Model)
  {
    QUndoCommand* visCmd = new QUndoCommand(tr("Create MarkerSet 3D Segments"));
    for (const auto& sdef : this->m_MarkerSet.segments)
    {
      bool exists = false;
      for (auto it = this->mp_Model->segments().constBegin(); it != this->mp_Model->segments().constEnd(); ++it)
      {
        if (it.value()->label.compare(sdef.label, Qt::CaseInsensitive) == 0)
        {
          exists = true;
          break;
        }
      }
      if (exists) continue;
      QVector<int> mIds;
      QVector<Pair> links;
      for (const auto& lk : sdef.links)
      {
        int idA = findMarkerIdByName(this->mp_Acquisition, lk.first);
        int idB = findMarkerIdByName(this->mp_Acquisition, lk.second);
        if (idA >= 0 && idB >= 0 && idA != idB)
        {
          if (!mIds.contains(idA)) mIds.push_back(idA);
          if (!mIds.contains(idB)) mIds.push_back(idB);
          links.push_back(Pair(idA, idB));
        }
      }
      if (!links.isEmpty())
      {
        QColor scol = sdef.color.isValid() ? sdef.color : QColor("#2ecc71");
        new InsertSegment(this->mp_Model, new Segment(sdef.label, this->m_MarkerSet.name, scol, mIds, links, QVector<Triad>()), visCmd);
        ++segCreated;
      }
    }
    if (visCmd->childCount() > 0)
      emit pushVisualUndoCommand(visCmd);
    else
      delete visCmd;
  }
  LOG_INFO(tr("Applied MarkerSet: %1 colors, %2 new segments.").arg(changedColors).arg(segCreated));
}

void MarkerSetDockWidget::onLinkSelectedMarkers()
{
  if (!this->mp_Acquisition || !this->mp_Model) return;
  QList<int> selIds = this->selectedC3dMarkerIds();
  if (selIds.size() < 2)
  {
    QMessageBox::information(this, tr("Link Markers"),
                             tr("Select 2 or more markers (in lower table or Ctrl-click in 3D view) to link them in 3D."));
    return;
  }

  QVector<int> mIds = selIds.toVector();
  QVector<Pair> links;
  for (int i = 0; i + 1 < selIds.size(); ++i)
    links.push_back(Pair(selIds[i], selIds[i + 1]));

  QString segName = QString("Link_%1_%2").arg(this->mp_Acquisition->pointLabel(selIds[0]),
                                             this->mp_Acquisition->pointLabel(selIds.last()));
  emit pushVisualUndoCommand(new InsertSegment(
      this->mp_Model,
      new Segment(segName, "Custom Link", QColor("#38bdf8"), mIds, links, QVector<Triad>())));

  mokka::biomech::SegmentSpec sd;
  sd.label = segName;
  sd.color = QColor("#38bdf8");
  for (int i = 0; i + 1 < selIds.size(); ++i)
  {
    QString la = this->mp_Acquisition->pointLabel(selIds[i]);
    QString lb = this->mp_Acquisition->pointLabel(selIds[i + 1]);
    sd.links.append(qMakePair(la, lb));
    if (!sd.markerLabels.contains(la)) sd.markerLabels.append(la);
    if (!sd.markerLabels.contains(lb)) sd.markerLabels.append(lb);
  }
  this->m_MarkerSet.segments.append(sd);
}

void MarkerSetDockWidget::onSwapTwoMarkers()
{
  QList<int> selIds = this->selectedC3dMarkerIds();
  if (selIds.size() != 2 || !this->mp_Acquisition)
  {
    QMessageBox::information(this, tr("Swap Markers"), tr("Select exactly 2 markers in the C3D table or 3D view."));
    return;
  }
  int ff = this->mp_Acquisition->firstFrame();
  int nFrames = this->mp_Acquisition->pointFrameNumber();
  int f1 = std::max(0, std::min(nFrames - 1, std::min(this->mp_SwapStartSpin->value(), this->mp_SwapEndSpin->value()) - ff));
  int f2 = std::max(0, std::min(nFrames - 1, std::max(this->mp_SwapStartSpin->value(), this->mp_SwapEndSpin->value()) - ff));

  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  auto pA = btkPts->GetItem(pts[selIds[0]]->btkidx);
  auto pB = btkPts->GetItem(pts[selIds[1]]->btkidx);
  btk::Point::Values vA = pA->GetValues(), vB = pB->GetValues();
  btk::Point::Residuals rA = pA->GetResiduals(), rB = pB->GetResiduals();
  for (int i = f1; i <= f2; ++i)
  {
    for (int c = 0; c < 3; ++c) std::swap(vA(i, c), vB(i, c));
    std::swap(rA(i), rB(i));
  }
  QSharedPointer<QList<btk::Point::Values>> vals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> ress(new QList<btk::Point::Residuals>());
  vals->append(vA); vals->append(vB);
  ress->append(rA); ress->append(rB);
  emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, selIds, vals, ress));
}

void MarkerSetDockWidget::onStitchTwoMarkers()
{
  QList<int> selIds = this->selectedC3dMarkerIds();
  if (selIds.size() != 2 || !this->mp_Acquisition)
  {
    QMessageBox::information(this, tr("Stitch"), tr("Select 2 markers (primary receives missing frames from secondary)."));
    return;
  }
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  auto pA = btkPts->GetItem(pts[selIds[0]]->btkidx);
  auto pB = btkPts->GetItem(pts[selIds[1]]->btkidx);
  btk::Point::Values vA = pA->GetValues(), vB = pB->GetValues();
  btk::Point::Residuals rA = pA->GetResiduals(), rB = pB->GetResiduals();
  for (int i = 0; i < vA.rows(); ++i)
  {
    if (rA(i) < 0.0 && rB(i) >= 0.0)
    {
      vA(i, 0) = vB(i, 0); vA(i, 1) = vB(i, 1); vA(i, 2) = vB(i, 2);
      rA(i) = rB(i); rB(i) = -1.0; vB(i, 0) = vB(i, 1) = vB(i, 2) = 0.0;
    }
  }
  QSharedPointer<QList<btk::Point::Values>> vals(new QList<btk::Point::Values>());
  QSharedPointer<QList<btk::Point::Residuals>> ress(new QList<btk::Point::Residuals>());
  vals->append(vA); vals->append(vB);
  ress->append(rA); ress->append(rB);
  emit pushAcquisitionUndoCommand(new SetPointsValues(this->mp_Acquisition, selIds, vals, ress));
}

void MarkerSetDockWidget::onToggleVirtual()
{
  QList<int> selIds = this->selectedC3dMarkerIds();
  if (selIds.isEmpty() || !this->mp_Acquisition) return;
  QUndoCommand* cmd = new QUndoCommand(tr("Toggle Virtual Marker"));
  for (int id : selIds)
  {
    Point::Type next = (this->mp_Acquisition->pointType(id) == Point::Marker) ? Point::VirtualMarker : Point::Marker;
    new EditPointType(this->mp_Acquisition, id, next, cmd);
  }
  emit pushAcquisitionUndoCommand(cmd);
}

void MarkerSetDockWidget::onAutoMatchUnlabeled()
{
  if (!this->mp_Acquisition) return;
  QStringList missing;
  for (const auto& m : this->m_MarkerSet.markers)
    if (findMarkerIdByName(this->mp_Acquisition, m.label) < 0)
      missing << m.label;
  if (missing.isEmpty()) return;

  QUndoCommand* cmd = new QUndoCommand(tr("Auto-Assign Unlabeled"));
  int k = 0;
  const auto& pts = this->mp_Acquisition->points();
  for (auto it = pts.constBegin(); it != pts.constEnd() && k < missing.size(); ++it)
  {
    Point* p = it.value();
    if (p->type == Point::Marker &&
        (p->label.startsWith("*") || p->label.startsWith("C_") || p->label.startsWith("Uname*", Qt::CaseInsensitive)))
    {
      new EditPointLabel(this->mp_Acquisition, it.key(), missing[k++], cmd);
    }
  }
  if (cmd->childCount() > 0) emit pushAcquisitionUndoCommand(cmd);
  else delete cmd;
}

void MarkerSetDockWidget::refreshExpectedTable()
{
  this->mp_ExpectedTable->setRowCount(this->m_MarkerSet.markers.size());
  int matched = 0;
  for (int i = 0; i < this->m_MarkerSet.markers.size(); ++i)
  {
    const auto& m = this->m_MarkerSet.markers[i];
    bool ok = this->mp_Acquisition && (findMarkerIdByName(this->mp_Acquisition, m.label) >= 0);
    if (ok) ++matched;

    QTableWidgetItem* c0 = new QTableWidgetItem(m.label);
    if (m.color.isValid()) c0->setForeground(m.color);
    this->mp_ExpectedTable->setItem(i, 0, c0);
    this->mp_ExpectedTable->setItem(i, 1, new QTableWidgetItem(m.segment));
    QTableWidgetItem* c2 = new QTableWidgetItem(ok ? tr("OK") : tr("Missing"));
    c2->setForeground(ok ? QColor("#1b8a3a") : QColor("#b83227"));
    this->mp_ExpectedTable->setItem(i, 2, c2);
  }
  this->mp_SetTitleLabel->setText(tr("<b>%1</b> — %2/%3 matched, %4 segments")
                                  .arg(this->m_MarkerSet.name)
                                  .arg(matched)
                                  .arg(this->m_MarkerSet.markers.size())
                                  .arg(this->m_MarkerSet.segments.size()));
}

void MarkerSetDockWidget::refreshC3dTable()
{
  this->mp_C3dTable->setRowCount(0);
  if (!this->mp_Acquisition) return;
  const auto& pts = this->mp_Acquisition->points();
  auto btkPts = this->mp_Acquisition->btkAcquisition()->GetPoints();
  int nFrames = this->mp_Acquisition->pointFrameNumber();
  int row = 0;
  for (auto it = pts.constBegin(); it != pts.constEnd(); ++it)
  {
    Point* p = it.value();
    if (p->type != Point::Marker && p->type != Point::VirtualMarker && p->type != Point::VirtualMarkerForFrame)
      continue;
    auto bp = btkPts->GetItem(p->btkidx);
    const auto& res = bp->GetResiduals();
    int valid = 0, gaps = 0;
    bool inGap = false;
    for (int f = 0; f < res.rows(); ++f)
    {
      if (res(f) >= 0.0) { ++valid; inGap = false; }
      else if (!inGap) { inGap = true; ++gaps; }
    }
    double pct = nFrames > 0 ? (100.0 * valid / nFrames) : 0.0;

    this->mp_C3dTable->insertRow(row);
    QTableWidgetItem* lblItem = new QTableWidgetItem(p->label);
    lblItem->setData(Qt::UserRole, it.key());
    this->mp_C3dTable->setItem(row, 0, lblItem);
    this->mp_C3dTable->setItem(row, 1, new QTableWidgetItem(p->type == Point::Marker ? tr("Marker") : tr("Virtual")));
    this->mp_C3dTable->setItem(row, 2, new QTableWidgetItem(QString::number(pct, 'f', 1) + "%"));
    this->mp_C3dTable->setItem(row, 3, new QTableWidgetItem(QString::number(gaps)));
    ++row;
  }
}
