# Install script for directory: C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO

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
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/btk-0.2" TYPE STATIC_LIBRARY FILES "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/build-core/bin/libBTKIO.a")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/btk-0.2/IO" TYPE FILE FILES
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkAMTIForcePlatformFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkANBFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkANCFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkANGFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkASCIIFileWriter.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkAcquisitionFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkAcquisitionFileIOFactory.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkAcquisitionFileIOHandle.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkAcquisitionFileReader.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkAcquisitionFileWriter.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkBinaryFileStream.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkBinaryFileStream_mmfstream.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkC3DFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkCALForcePlateFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkCLBFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkDelsysEMGFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkEMFFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkEMxFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkGRxFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkMDFFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkMOMFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkMotionAnalysisFileIOUtils.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkMultiSTLFileWriter.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkPWRFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkRAxFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkRICFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkTDFFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkTRBFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkTRCFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkXLSOrthoTrakFileIO.h"
    "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/Code/IO/btkXMOVEFileIO.h"
    )
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
if(CMAKE_INSTALL_LOCAL_ONLY)
  file(WRITE "C:/Users/Amir/.gemini/antigravity/scratch/MokkaPro/build-core/Code/IO/install_local_manifest.txt"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
endif()
