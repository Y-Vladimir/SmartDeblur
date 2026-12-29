#------------------------------------------------------------------------------
# FFTW, double precision
#
find_path(FFTW_INCLUDE_DIR fftw3.h)
find_library(FFTW_LIBRARY NAMES fftw3 libfftw3-3)
# Some builds of FFTW have threads support inside the main library
find_library(FFTW_THREADS_LIBRARY NAMES fftw3_threads)

if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
  # Bundled version is 32-bit only
  find_path(FFTW_INCLUDE_DIR fftw3.h PATHS ${CMAKE_CURRENT_SOURCE_DIR}/FFTW)
  find_library(FFTW_LIBRARY NAMES libfftw3-3 PATHS ${CMAKE_CURRENT_SOURCE_DIR}/FFTW/libs)
endif()
if(NOT FFTW_INCLUDE_DIR OR NOT FFTW_LIBRARY)
  message(FATAL_ERROR "FFTW3 is not found. Install it or set FFTW_INCLUDE_DIR and FFTW_LIBRARY")
endif()

#------------------------------------------------------------------------------
# Deconvolution engine. It must not depend on Qt
#
add_library(SmartDeblurEngine STATIC
  engine/Deconvolver.cpp
  engine/Deconvolver.h
  engine/FftWorkspace.cpp
  engine/FftWorkspace.h
  engine/Kernel.cpp
  engine/Kernel.h
  engine/LinearLight.cpp
  engine/LinearLight.h
  engine/Solvers.cpp
  engine/Solvers.h
  Models/ProcessingContext.h
  )
target_compile_features(SmartDeblurEngine PUBLIC cxx_std_11)
target_include_directories(SmartDeblurEngine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${FFTW_INCLUDE_DIR})
if(FFTW_THREADS_LIBRARY)
  target_link_libraries(SmartDeblurEngine PUBLIC ${FFTW_THREADS_LIBRARY})
endif()
find_package(Threads REQUIRED)
target_link_libraries(SmartDeblurEngine PUBLIC ${FFTW_LIBRARY} Threads::Threads)

#------------------------------------------------------------------------------
# Application, Qt 5 or Qt 6
#
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network Xml)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Everything except main() is a library to use it from tests
add_library(SmartDeblurApp STATIC
  CheckUpdatesThread.cpp
  CheckUpdatesThread.h
  DeconvolutionTool.cpp
  DeconvolutionTool.h
  HelpDialog.cpp
  HelpDialog.h
  HelpDialog.ui
  ImageUtils.cpp
  ImageUtils.h
  MainWindow.cpp
  MainWindow.h
  MainWindow.ui
  Models/Blur.h
  Models/FocusBlur.h
  Models/GaussianBlur.h
  Models/MotionBlur.h
  WorkerThread.cpp
  WorkerThread.h
  )
target_link_libraries(SmartDeblurApp PUBLIC
  SmartDeblurEngine
  Qt${QT_VERSION_MAJOR}::Widgets
  Qt${QT_VERSION_MAJOR}::Network
  Qt${QT_VERSION_MAJOR}::Xml
  )

if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
  # INTERFACE compiles it into each executable. The linker would skip it in a static library
  target_sources(SmartDeblurApp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/MinGWThreadExit.cpp)
endif()

add_executable(SmartDeblur WIN32
  main.cpp
  MainResources.qrc
  )
if(WIN32)
  enable_language(RC)
  target_sources(SmartDeblur PRIVATE SmartDeblur.rc)
endif()
if(APPLE)
  target_sources(SmartDeblur PRIVATE Icons/Logo2.icns)
  set_source_files_properties(Icons/Logo2.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  set_target_properties(SmartDeblur PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    )
endif()
target_link_libraries(SmartDeblur PRIVATE SmartDeblurApp)

install(TARGETS SmartDeblur RUNTIME DESTINATION bin BUNDLE DESTINATION .)
