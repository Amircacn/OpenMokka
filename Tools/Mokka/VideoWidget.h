#ifndef VideoWidget_h
#define VideoWidget_h

#include "TimeEventFunctors.h"

#include <QWidget>
#include <QMap>
#include <QString>

class Acquisition;
class QLabel;
class QPushButton;

typedef QMap<int, qint64> VideoDelays;

class VideoWidget : public QWidget
{
  Q_OBJECT

public:
  VideoWidget(QWidget* parent = nullptr);

  Acquisition* acquisition() {return this->mp_Acquisition;};
  void setAcquisition(Acquisition* acq) {this->mp_Acquisition = acq;};
  VideoDelays* delays() {return this->mp_Delays;}
  void setDelays(VideoDelays* delays) {this->mp_Delays = delays;};
  void setCurrentFrameFunctor(btk::VTKCurrentFrameFunctor::Pointer functor) {this->mp_CurrentFrameFunctor = functor;};

  void start();
  void stop();
  void render();
  void show(bool s);

  void copy(VideoWidget* source);

protected:
  void dragEnterEvent(QDragEnterEvent* event);
  void dragLeaveEvent(QDragLeaveEvent* event);
  void dropEvent(QDropEvent* event);
  void paintEvent(QPaintEvent* event);

private slots:
  void openExternalPlayer();

private:
  void setVideoVisible(bool v);

  Acquisition* mp_Acquisition;
  VideoDelays* mp_Delays;
  int m_VideoId;
  QString m_CurrentVideoPath;
  bool m_HasVideo;
  QWidget* mp_InfoPanel;
  QLabel* mp_InfoLabel;
  QPushButton* mp_OpenExternalButton;
  btk::VTKCurrentFrameFunctor::Pointer mp_CurrentFrameFunctor;
};

#endif // VideoWidget_h
