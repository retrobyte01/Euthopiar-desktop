cmake_minimum_required(VERSION 3.21)
project(euthopiar LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(qt_components Core Gui Network Qml Quick QuickControls2 Test)
if(UNIX AND NOT APPLE)
  list(APPEND qt_components DBus)
endif()
find_package(Qt6 REQUIRED COMPONENTS ${qt_components})

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB euthopiar_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM euthopiar_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(euthopiar_core STATIC ${euthopiar_sources})
target_include_directories(euthopiar_core PUBLIC src)
target_link_libraries(euthopiar_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2)
if(UNIX AND NOT APPLE)
  target_link_libraries(euthopiar_core PUBLIC Qt6::DBus)
endif()
if(MSVC)
  target_compile_options(euthopiar_core PUBLIC /W3 /utf-8)
else()
  target_compile_options(euthopiar_core PUBLIC -Wall -Wextra)
endif()

if(WIN32)
  add_executable(euthopiar WIN32 src/main.cpp src/resources.qrc share/euthopiar.rc)
else()
  add_executable(euthopiar src/main.cpp src/resources.qrc)
endif()
target_link_libraries(euthopiar PRIVATE euthopiar_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(euthopiar_tests tests/euthopiar_tests.cpp src/resources.qrc)
target_link_libraries(euthopiar_tests PRIVATE euthopiar_core Qt6::Test)
add_test(NAME euthopiar_tests COMMAND euthopiar_tests)
set_tests_properties(euthopiar_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
if(WIN32)
  install(TARGETS euthopiar RUNTIME DESTINATION .)
  install(FILES LICENSE NOTICE.md DESTINATION .)
else()
  install(TARGETS euthopiar RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
  install(FILES share/euthopiar.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
  install(FILES share/euthopiar.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
  install(FILES LICENSE NOTICE.md DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/euthopiar)
endif()
