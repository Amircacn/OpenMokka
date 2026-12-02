# Install script for directory: C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files (x86)/BTK")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

# Set path to fallback-tool for dependency-resolution.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "C:/msys64/ucrt64/bin/objdump.exe")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/btk-0.2" TYPE STATIC_LIBRARY FILES "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/build-core/bin/libBTKCommon.a")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/btk-0.2/Common" TYPE FILE FILES
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkAcquisition.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkAnalog.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkAnalogCollection.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkCollection.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkConvert.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkDataObject.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkEvent.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkEventCollection.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkException.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkForcePlatform.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkForcePlatformCollection.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkForcePlatformTypes.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkIMU.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkIMUCollection.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkMacro.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkMeasure.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkMetaData.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkMetaDataInfo.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkMetaDataUtils.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkObject.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkPoint.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkPointCollection.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkProcessObject.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkSharedPtr.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkTriangleMesh.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkWrench.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/Common/btkWrenchCollection.h"
    )
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/build-core/Code/Common/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
