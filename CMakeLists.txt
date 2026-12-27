cmake_minimum_required(VERSION 3.21)
project(omastudy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Sql Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB omastudy_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omastudy_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(omastudy_core STATIC ${omastudy_sources})
target_include_directories(omastudy_core PUBLIC src)
target_link_libraries(omastudy_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Sql)
target_compile_options(omastudy_core PUBLIC -Wall -Wextra)

add_executable(omastudy src/main.cpp src/resources.qrc)
target_link_libraries(omastudy PRIVATE omastudy_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
foreach(name planner database backend importer essays notebook goal agent mocks edge edgewin days shelf month mockreader)
  add_executable(${name}_tests tests/${name}_tests.cpp src/resources.qrc)
  target_link_libraries(${name}_tests PRIVATE omastudy_core Qt6::Test)
  add_test(NAME ${name}_tests COMMAND ${name}_tests)
endforeach()
# Six months of use written out for review; not a test, so not in ctest.
add_executable(simulation tests/simulation.cpp src/resources.qrc)
target_link_libraries(simulation PRIVATE omastudy_core)
add_executable(omastudy_tests tests/omastudy_tests.cpp src/resources.qrc)
target_link_libraries(omastudy_tests PRIVATE omastudy_core Qt6::Test)
add_test(NAME omastudy_tests COMMAND omastudy_tests)
set_tests_properties(omastudy_tests days_tests edge_tests edgewin_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS omastudy RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omastudy.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omastudy.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omastudy)
