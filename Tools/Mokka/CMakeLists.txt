FIND_PACKAGE(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Svg)

SET(MOKKA_VERSION_MAJOR 0)
SET(MOKKA_VERSION_MINOR 8)
SET(MOKKA_VERSION_PATCH 0)
IF (MOKKA_VERSION_PATCH EQUAL 0)
  SET(MOKKA_VERSION_STRING "${MOKKA_VERSION_MAJOR}.${MOKKA_VERSION_MINOR}")
ELSE (MOKKA_VERSION_PATCH EQUAL 0)
  SET(MOKKA_VERSION_STRING "${MOKKA_VERSION_MAJOR}.${MOKKA_VERSION_MINOR}.${MOKKA_VERSION_PATCH}")
ENDIF (MOKKA_VERSION_PATCH EQUAL 0)

INCLUDE(${BTK_CMAKE_MODULE_PATH}/btkMinizipSources.cmake)

CONFIGURE_FILE(${CMAKE_CURRENT_SOURCE_DIR}/mokkaConfigure.h.in
               ${CMAKE_CURRENT_BINARY_DIR}/mokkaConfigure.h @ONLY IMMEDIATE)

SET(Mokka_CPP
  Acquisition.cpp
  About.cpp
  AbstractMultiView.cpp
  AbstractView.cpp
  ChartCycleSettingDialog.cpp
  ChartCycleSettingsManager.cpp
  ChartDialog.cpp
  ChartExportDialog.cpp
  ChartOptionsWidget.cpp
  ChartImagePreview.cpp
  ChartWidget.cpp
  CompositeView.cpp
  ExportASCIIDialog.cpp
  ExportSTLDialog.cpp
  ExportImageSeriesDialog.cpp
  FileInfoDockWidget.cpp
  GapRangeDockWidget.cpp
  ImportAssistantDialog.cpp
  LoggerWidget.cpp
  LoggerVTKOutput.cpp
  MainWindow.cpp
  MarkerSetDockWidget.cpp
  Metadata.cpp
  MetadataView.cpp
  Model.cpp
  ModelDockWidget.cpp
  ModelTreeWidget.cpp
  MultiViewWidget.cpp
  NewEventDialog.cpp
  NewItemDialog.cpp
  NewLayoutDialog.cpp
  NewModelDialog.cpp
  NewSegmentDialog.cpp
  Preferences_Layouts.cpp
  ProgressWidget.cpp
  TimeEventBarWidget.cpp
  TimeEventControlerWidget.cpp
  TimeEventFunctors.cpp
  ToolsData.cpp
  ToolsManager.cpp
  Tools/AnalogToolOptionDialog.cpp
  Tools/AutoGaitCycleTool.cpp
  Tools/EmgForceTools.cpp
  Tools/EnhancedExportTool.cpp
  Tools/FilterAnalog.cpp
  Tools/FilterMarkersTool.cpp
  Tools/GaitEventDetection.cpp
  Tools/GapFillTool.cpp
  Tools/MarkerSetLabelingTool.cpp
  Tools/RectifyAnalog.cpp
  Tools/RemoveAnalogOffset.cpp
  Tools/ScaleAnalog.cpp
  Tools/SmoothAnalog.cpp
  RibbonToolbarWidget.cpp
  UndoCommands.cpp
  UpdateManager.cpp
  UpdateManager_controller.cpp
  UpdateManager_installer.cpp
  UpdateManager_version.cpp
  Viz3DWidget.cpp
  VideoWidget.cpp
  VizRendererWidget.cpp
  main.cpp
  ${BTK_MINIZIP_SRCS}
  )

SET(Mokka_H
  Acquisition.h
  AbstractMultiView.h
  AbstractView.h
  ChartCycleSettingDialog.h
  ChartCycleSettingsManager.h
  ChartDialog.h
  ChartExportDialog.h
  ChartOptionsWidget.h
  ChartImagePreview.h
  ChartWidget.h
  CompositeView.h
  ExportASCIIDialog.h
  ExportSTLDialog.h
  ExportImageSeriesDialog.h
  FileInfoDockWidget.h
  GapRangeDockWidget.h
  ImportAssistantDialog.h
  LoggerWidget.h
  MainWindow.h
  MarkerSetDockWidget.h
  MetadataView.h
  Metadata.h
  Model.h
  ModelDockWidget.h
  ModelTreeWidget.h
  MultiViewWidget.h
  NewEventDialog.h
  NewItemDialog.h
  NewSegmentDialog.h
  Preferences_Layouts.h
  ProgressWidget.h
  TimeEventBarWidget.h
  TimeEventControlerWidget.h
  ToolsManager.h
  Tools/AnalogToolOptionDialog.h
  Tools/AutoGaitCycleTool.h
  Tools/FilterAnalogDialog.h
  Tools/FilterMarkersTool.h
  Tools/GaitEventDetectionDialog.h
  Tools/GapFillTool.h
  Tools/MarkerSetLabelingTool.h
  Tools/RemoveAnalogOffsetDialog.h
  Tools/ScaleAnalogDialog.h
  Tools/SmoothAnalogDialog.h
  RibbonToolbarWidget.h
  UpdateManager.h
  UpdateManager_p.h
  Viz3DWidget.h
  VideoWidget.h
  )

SET(Mokka_UI
  About.ui
  AbstractView.ui
  ChartCycleSettingDialog.ui
  ChartExportDialog.ui
  ChartOptionsWidget.ui
  ExportASCIIDialog.ui
  ExportSTLDialog.ui
  ExportImageSeriesDialog.ui
  FileInfoDockWidget.ui
  ImportAssistantDialog.ui
  MainWindow.ui
  Metadata.ui
  ModelDockWidget.ui
  NewEventDialog.ui
  NewItemDialog.ui
  NewSegmentDialog.ui
  ProgressWidget.ui
  TimeEventControlerWidget.ui
  Tools/AnalogToolOptionDialog.ui
  Tools/GaitEventDetectionDialog.ui
  UpdateManagerNewVersionDialog.ui
  UpdateManagerInstallerDialog.ui
  )

SET(Mokka_QRC
  images.qrc)

IF(APPLE)
  SET(Mokka_UI ${Mokka_UI} Preferences_mac.ui)
  SET(Mokka_H ${Mokka_H} Preferences_mac.h)
  SET(Mokka_CPP ${Mokka_CPP} Preferences_mac.mm)
ELSE(APPLE)
  SET(Mokka_UI ${Mokka_UI} Preferences.ui)
  SET(Mokka_H ${Mokka_H} Preferences.h)
  SET(Mokka_CPP ${Mokka_CPP} Preferences.cpp)
ENDIF(APPLE)

INCLUDE_DIRECTORIES(${CMAKE_CURRENT_BINARY_DIR}
                    ${CMAKE_CURRENT_SOURCE_DIR}
                    ${BTK_SOURCE_DIR}/Utilities/ParserCmdLine
                    ${BTK_MINIZIP_INCLUDE_DIR})

QT6_WRAP_UI(Mokka_UI_H ${Mokka_UI})
QT6_WRAP_CPP(Mokka_MOC ${Mokka_H})
QT6_ADD_RESOURCES(Mokka_RCC ${Mokka_QRC})

IF(WIN32)
  FILE(WRITE "${CMAKE_CURRENT_BINARY_DIR}/Icon.rc" "IDI_ICON1 ICON DISCARDABLE \"Resources\\\\Mokka.ico\"")
  CONFIGURE_FILE(${CMAKE_CURRENT_SOURCE_DIR}/Resources/Mokka.rc.in
                 ${CMAKE_CURRENT_BINARY_DIR}/InfoVersion.rc @ONLY IMMEDIATE)
  SET(Mokka_CPP ${Mokka_CPP} InfoVersion.rc)
  SET(GUI WIN32)
  SET(MOKKA_ICON "${CMAKE_CURRENT_BINARY_DIR}/Icon.rc")
  IF(MSVC)
    SET(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /SUBSYSTEM:WINDOWS")
  ENDIF()
ELSEIF(APPLE)
  SET(GUI MACOSX_BUNDLE)
  SET(MACOSX_BUNDLE_ICON_FILE "Mokka.icns")
  SET(MACOSX_BUNDLE_INFO_STRING "OpenMokka ${MOKKA_VERSION_STRING}, Open-Source Biomechanics and Motion Capture Suite (BSD-3-Clause).")
  SET(MACOSX_BUNDLE_GUI_IDENTIFIER "org.openmokka.OpenMokka")
  SET(MACOSX_BUNDLE_BUNDLE_NAME "OpenMokka")
  SET(MACOSX_BUNDLE_EXECUTABLE_NAME "OpenMokka")
  SET(MACOSX_BUNDLE_SHORT_VERSION_STRING "${MOKKA_VERSION_STRING}")
  SET(MACOSX_BUNDLE_LONG_VERSION_STRING "Version ${MOKKA_VERSION_STRING}")
  SET(MACOSX_BUNDLE_BUNDLE_VERSION "1")
  SET(MACOSX_BUNDLE_COPYRIGHT "OpenMokka Contributors and BTK (BSD-3-Clause)")
  SET(MOKKA_ICON "${CMAKE_CURRENT_SOURCE_DIR}/Resources/${MACOSX_BUNDLE_ICON_FILE}")
  SET_SOURCE_FILES_PROPERTIES("${MOKKA_ICON}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
ENDIF(WIN32)

ADD_LIBRARY(MokkaBiomech STATIC
  Biomech/SignalProcessing.cpp
  Biomech/GapFilling.cpp
  Biomech/GaitAnalysis.cpp
  Biomech/MarkerSet.cpp
)
TARGET_INCLUDE_DIRECTORIES(MokkaBiomech PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Biomech)
TARGET_LINK_LIBRARIES(MokkaBiomech PUBLIC BTKCommon BTKBasicFilters Qt6::Core Qt6::Gui)

ADD_EXECUTABLE(Mokka ${GUI} ${MOKKA_ICON} ${Mokka_UI_H} ${Mokka_MOC} ${Mokka_RCC} ${Mokka_CPP})
TARGET_LINK_LIBRARIES(Mokka
  MokkaBiomech
  BTKCommon
  BTKIO
  BTKBasicFilters
  BTKVTK
  VTK::GUISupportQt
  VTK::FiltersExtraction
  VTK::InteractionStyle
  VTK::RenderingCore
  VTK::RenderingOpenGL2
  VTK::RenderingFreeType
  VTK::RenderingAnnotation
  VTK::ChartsCore
  VTK::ViewsContext2D
  VTK::RenderingContext2D
  VTK::RenderingContextOpenGL2
  VTK::IOImage
  Qt6::Core
  Qt6::Gui
  Qt6::Widgets
  Qt6::Network
  Qt6::Svg
)

IF(APPLE)
  TARGET_LINK_LIBRARIES(Mokka "-framework Cocoa")
ENDIF(APPLE)

VTK_MODULE_AUTOINIT(
  TARGETS Mokka
  MODULES
    VTK::RenderingCore
    VTK::RenderingOpenGL2
    VTK::RenderingFreeType
    VTK::RenderingContext2D
    VTK::RenderingContextOpenGL2
    VTK::InteractionStyle
)

ADD_EXECUTABLE(MokkaBiomechTests Biomech/test_biomech.cpp)
TARGET_LINK_LIBRARIES(MokkaBiomechTests PRIVATE MokkaBiomech Qt6::Core Qt6::Gui)

ADD_EXECUTABLE(MokkaC3DPipelineTests Biomech/test_c3d_pipeline.cpp)
TARGET_LINK_LIBRARIES(MokkaC3DPipelineTests PRIVATE MokkaBiomech BTKIO BTKBasicFilters Qt6::Core Qt6::Gui)

SET(MOKKA_HELP_DIR "${BTK_EXECUTABLE_PATH}/MokkaHelp")
IF(APPLE)
  CONFIGURE_FILE("${BTK_CMAKE_MODULE_PATH}/OSXBundle/ApplicationInfo.plist.in" "${CMAKE_CURRENT_BINARY_DIR}/MokkaInfo.plist")
  SET_TARGET_PROPERTIES(Mokka PROPERTIES
    OUTPUT_NAME "OpenMokka"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_BINARY_DIR}/MokkaInfo.plist")
  SET(MOKKA_HELP_DIR "${BTK_EXECUTABLE_PATH}/OpenMokka.app/Contents/Resources/MokkaHelp")
ENDIF(APPLE)

IF(EXISTS "${BTK_BINARY_DIR}/Documentation/MokkaHelp")
  ADD_CUSTOM_COMMAND(TARGET Mokka PRE_LINK
                     COMMAND ${CMAKE_COMMAND} -E copy_directory "${BTK_BINARY_DIR}/Documentation/MokkaHelp" "${MOKKA_HELP_DIR}")
ENDIF()
IF(EXISTS "${BTK_SOURCE_DIR}/docs/OpenMokka_User_Manual.pdf")
  ADD_CUSTOM_COMMAND(TARGET Mokka PRE_LINK
                     COMMAND ${CMAKE_COMMAND} -E make_directory "${MOKKA_HELP_DIR}"
                     COMMAND ${CMAKE_COMMAND} -E copy_if_different "${BTK_SOURCE_DIR}/docs/OpenMokka_User_Manual.pdf" "${MOKKA_HELP_DIR}/OpenMokka_User_Manual.pdf")
ENDIF()

IF(NOT BTK_INSTALL_NO_RUNTIME)
  IF(APPLE)
    INSTALL(TARGETS Mokka BUNDLE DESTINATION . COMPONENT RuntimeLibraries)
  ELSEIF(WIN32 OR UNIX)
    INSTALL(TARGETS Mokka RUNTIME DESTINATION ${BTK_INSTALL_BIN_DIR_CM24} COMPONENT RuntimeLibraries)
  ENDIF()
ENDIF(NOT BTK_INSTALL_NO_RUNTIME)
