#ifndef VizRendererWidget_h
#define VizRendererWidget_h

#ifndef NOMINMAX
  #define NOMINMAX
#endif

#include <QVTKOpenGLNativeWidget.h>
#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkRenderWindowInteractor.h>

typedef QVTKOpenGLNativeWidget QVTKWidgetX;
typedef vtkGenericOpenGLRenderWindow VizRendererWindow;

class VizRendererWidget : public QVTKWidgetX
{
public:
  VizRendererWidget(QWidget* parent = nullptr, void* onlyforCompatibility = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
  vtkRenderWindow* GetRenderWindow() const { return this->renderWindow(); }
  void SetRenderWindow(vtkRenderWindow* w) { this->setRenderWindow(w); }
};

#endif // VizRendererWidget_h
