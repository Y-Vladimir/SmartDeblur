# Engine tests don't need Qt
add_executable(EngineTests EngineTests.cpp)
target_link_libraries(EngineTests PRIVATE SmartDeblurEngine)
add_test(NAME engine COMMAND EngineTests)

# Application tests drive the real main window by user events
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
add_executable(AppTests AppTests.cpp ${PROJECT_SOURCE_DIR}/src/MainResources.qrc)
target_link_libraries(AppTests PRIVATE SmartDeblurApp Qt${QT_VERSION_MAJOR}::Test)
add_test(NAME app COMMAND AppTests)

set_tests_properties(engine app PROPERTIES TIMEOUT 600)
set_tests_properties(app PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
