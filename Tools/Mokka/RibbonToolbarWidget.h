#ifndef RibbonToolbarWidget_h
#define RibbonToolbarWidget_h

#include <QToolBar>

class QAction;
class QTabWidget;
class QToolButton;
class QWidget;
class ToolsManager;

class RibbonToolbarWidget : public QToolBar
{
  Q_OBJECT

public:
  RibbonToolbarWidget(ToolsManager* toolsManager,
                      QAction* actionOpen,
                      QAction* actionSave,
                      QAction* actionSaveAs,
                      QAction* actionReload,
                      QAction* actionUndo,
                      QAction* actionRedo,
                      QAction* actionExportC3D,
                      QAction* actionExportASCII,
                      QAction* actionCreateMarker,
                      QAction* actionDistMarker,
                      QAction* actionAngleMarker,
                      QAction* actionLayout3DOnly,
                      QAction* actionLayout3DVerbose,
                      QAction* actionLayout3DCharts,
                      QAction* actionModelDock,
                      QAction* actionInfoDock,
                      QAction* actionMetadata,
                      QAction* actionPrefs,
                      QAction* actionZoomRoi,
                      QAction* actionCropRoi,
                      QAction* actionReframe,
                      QAction* actionButterfly,
                      QAction* actionNewSegment,
                      QAction* actionHelp,
                      QWidget* parent = 0);

private:
  QWidget* createGroup(const QString& title, const QList<QAction*>& actions, QWidget* tab);
  QToolButton* makeRibbonButton(QAction* action, const QIcon& fallbackIcon, const QString& labelOverride = QString(), QWidget* parent = 0);
  QAction* safeToolAction(ToolsManager* mgr, const QString& exactText, const QIcon& icon, const QString& statusTip = QString());

  QTabWidget* mp_Tabs;
};

#endif // RibbonToolbarWidget_h
