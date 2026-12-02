#include "VideoWidget.h"
#include "Acquisition.h"
#include "UserDefined.h"
#include "LoggerMessage.h"

#include <QTreeWidgetItem>
#include <QPainter>
#include <QPaintEvent>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QDesktopServices>
#include <QUrl>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>

VideoWidget::VideoWidget(QWidget* parent)
: QWidget(parent), mp_CurrentFrameFunctor()
{
  this->mp_Acquisition = 0;
  this->mp_Delays = 0;
  this->m_VideoId = -1;
  this->m_HasVideo = false;
  this->setAcceptDrops(true);

  QPalette p(this->palette());
  p.setColor(QPalette::Window, Qt::black);
  this->setAutoFillBackground(true);
  this->setPalette(p);

  this->mp_InfoPanel = new QWidget(this);
  this->mp_InfoLabel = new QLabel(this->mp_InfoPanel);
  this->mp_InfoLabel->setAlignment(Qt::AlignCenter);
  this->mp_InfoLabel->setStyleSheet("color: #e0e0e0; font-size: 13px;");
  this->mp_OpenExternalButton = new QPushButton(tr("Open Video in System Player"), this->mp_InfoPanel);
  this->mp_OpenExternalButton->setMaximumWidth(240);
  connect(this->mp_OpenExternalButton, SIGNAL(clicked()), this, SLOT(openExternalPlayer()));

  QVBoxLayout* panelLayout = new QVBoxLayout(this->mp_InfoPanel);
  panelLayout->addStretch();
  panelLayout->addWidget(this->mp_InfoLabel, 0, Qt::AlignCenter);
  panelLayout->addWidget(this->mp_OpenExternalButton, 0, Qt::AlignCenter);
  panelLayout->addStretch();

  QVBoxLayout* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(this->mp_InfoPanel);
  this->setVideoVisible(false);
}

void VideoWidget::start() {}
void VideoWidget::stop() { this->render(); }

void VideoWidget::render()
{
  if (this->m_HasVideo && this->mp_Acquisition && this->mp_Delays && this->mp_CurrentFrameFunctor)
  {
    qint64 pos = static_cast<qint64>(static_cast<double>((*this->mp_CurrentFrameFunctor)() - 1) / this->mp_Acquisition->pointFrequency() * 1000.0) - this->mp_Delays->value(this->m_VideoId, 0);
    QString fname = this->mp_Acquisition->videoFilename(this->m_VideoId);
    this->mp_InfoLabel->setText(QString("%1\nSync Time: %2 ms  (Delay: %3 ms)")
                                .arg(fname)
                                .arg(pos)
                                .arg(this->mp_Delays->value(this->m_VideoId, 0)));
  }
}

void VideoWidget::show(bool s)
{
  if (!s)
  {
    this->m_HasVideo = false;
    this->m_CurrentVideoPath.clear();
    this->setVideoVisible(false);
  }
}

void VideoWidget::copy(VideoWidget* source)
{
  this->mp_Acquisition = source->mp_Acquisition;
  this->mp_Delays = source->mp_Delays;
  this->mp_CurrentFrameFunctor = source->mp_CurrentFrameFunctor;
}

void VideoWidget::dragEnterEvent(QDragEnterEvent* event)
{
  event->ignore();
  if (event->mimeData()->hasFormat("application/x-qabstractitemmodeldatalist"))
  {
    QTreeWidget* treeWidget = qobject_cast<QTreeWidget*>(event->source());
    if (treeWidget)
    {
      QList<QTreeWidgetItem*> selectedItems = treeWidget->selectedItems();
      for (QList<QTreeWidgetItem*>::const_iterator it = selectedItems.begin(); it != selectedItems.end(); ++it)
      {
        if ((*it)->type() != VideoType)
          return;
      }
      this->setVideoVisible(false);
      event->setDropAction(Qt::CopyAction);
      event->accept();
    }
  }
  this->QWidget::dragEnterEvent(event);
}

void VideoWidget::dragLeaveEvent(QDragLeaveEvent* event)
{
  if (this->m_HasVideo)
    this->setVideoVisible(true);
  this->QWidget::dragLeaveEvent(event);
}

void VideoWidget::dropEvent(QDropEvent* event)
{
  event->setDropAction(Qt::IgnoreAction);
  event->accept();
  QTreeWidget* treeWidget = qobject_cast<QTreeWidget*>(event->source());
  QTreeWidgetItem* video = treeWidget->selectedItems().at(0);
  int id = video->data(0, VideoId).toInt();
  QString videoFilePath = this->mp_Acquisition->videoPath(id) + "/" + this->mp_Acquisition->videoFilename(id);
  if (this->mp_Acquisition->videoPath(id).isEmpty())
  {
    LOG_ERROR("Error when loading the video file: File not found.");
    QMessageBox::warning(this, "Video player", "Video(s) must be in the same folder than the acquisition.");
  }
  else
  {
    LOG_INFO("Loaded video reference: " + this->mp_Acquisition->videoFilename(id));
    this->m_VideoId = id;
    this->m_CurrentVideoPath = videoFilePath;
    this->m_HasVideo = true;
    this->setVideoVisible(true);
    this->render();
  }
  this->QWidget::dropEvent(event);
}

void VideoWidget::paintEvent(QPaintEvent* event)
{
  if (!this->m_HasVideo)
  {
    QString str = "Drop video";
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::lightGray);
    QFont f = this->font();
    f.setPointSize(32);
    painter.setFont(f);
    QRect rect = painter.fontMetrics().boundingRect(str);
    QPoint center = this->geometry().center();
    painter.drawText(center - rect.center() - QPoint(0, rect.height() / 2), str);
    str = "from acquisition explorer";
    f.setPointSize(14);
    painter.setFont(f);
    QRect rect2 = painter.fontMetrics().boundingRect(str);
    painter.drawText(center - rect2.center() + QPoint(0, rect2.height()), str);
    painter.setPen(QPen(Qt::lightGray, 1.75, Qt::DashLine));
    qreal side = static_cast<qreal>(qMin(this->width() / 2, this->height() / 2));
    side = qMax(side, rect.width() + 30.0);
    painter.drawRoundedRect(QRectF(center - QPointF(side, side) / 2.0, QSizeF(side, side)), 25.0, 25.0);
  }
  else
  {
    this->QWidget::paintEvent(event);
  }
}

void VideoWidget::setVideoVisible(bool v)
{
  this->mp_InfoPanel->setVisible(v);
}

void VideoWidget::openExternalPlayer()
{
  if (!this->m_CurrentVideoPath.isEmpty())
    QDesktopServices::openUrl(QUrl::fromLocalFile(this->m_CurrentVideoPath));
}
