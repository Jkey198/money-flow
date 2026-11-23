cmake_minimum_required(VERSION 3.16)

project(MoneyFlow VERSION 0.1.0 DESCRIPTION "Personal finance manager" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(MONEYFLOW_BUILD_APP "Build the desktop application" ON)
option(MONEYFLOW_BUILD_TESTS "Build unit tests" ON)

set(qt_components Core)
if(MONEYFLOW_BUILD_APP)
  list(APPEND qt_components Widgets)
endif()
if(MONEYFLOW_BUILD_TESTS)
  list(APPEND qt_components Test)
endif()
find_package(Qt5 5.12 REQUIRED COMPONENTS ${qt_components})

function(moneyflow_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

# With Ninja, AUTOMOC re-runs only when CMakeLists.txt changes, not when a glob picks up a new
# file. When the globbed list changes, drop the AUTOMOC timestamp so pulled Q_OBJECT classes
# get moc'ed without wiping the build directory.
function(moneyflow_track_sources target)
  set(stamp "${CMAKE_CURRENT_BINARY_DIR}/${target}-sources.txt")
  string(REPLACE ";" "\n" listing "${ARGN}")
  set(previous "")
  if(EXISTS "${stamp}")
    file(READ "${stamp}" previous)
  endif()
  if(NOT previous STREQUAL listing)
    file(WRITE "${stamp}" "${listing}")
    file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/${target}_autogen/timestamp")
  endif()
endfunction()

# Sources are globbed per layer so adding a file never requires editing this file
# (keeps CMakeLists.txt free of merge conflicts in a team of four).
file(GLOB_RECURSE moneyflow_core_sources CONFIGURE_DEPENDS
  src/domain/*.cpp src/domain/*.h
  src/services/*.cpp src/services/*.h
  src/data/*.cpp src/data/*.h
)

# Domain, services and storage: no Widgets dependency, unit-testable in isolation
add_library(moneyflow_core STATIC ${moneyflow_core_sources})
target_include_directories(moneyflow_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(moneyflow_core PUBLIC Qt5::Core)
target_compile_definitions(moneyflow_core PUBLIC QT_DEPRECATED_WARNINGS)
moneyflow_set_warnings(moneyflow_core)
moneyflow_track_sources(moneyflow_core ${moneyflow_core_sources})

if(MONEYFLOW_BUILD_APP)
  file(GLOB_RECURSE moneyflow_ui_sources CONFIGURE_DEPENDS src/ui/*.cpp src/ui/*.h)

  add_executable(moneyflow WIN32 MACOSX_BUNDLE
    src/main.cpp
    ${moneyflow_ui_sources}
    resources/resources.qrc
  )
  target_link_libraries(moneyflow PRIVATE moneyflow_core Qt5::Widgets)
  target_compile_definitions(moneyflow PRIVATE MONEYFLOW_VERSION="${PROJECT_VERSION}")
  set_target_properties(moneyflow PROPERTIES
    OUTPUT_NAME "MoneyFlow"
    MACOSX_BUNDLE_BUNDLE_NAME "MoneyFlow"
    MACOSX_BUNDLE_GUI_IDENTIFIER "ru.hse.moneyflow"
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
  )
  moneyflow_set_warnings(moneyflow)
  moneyflow_track_sources(moneyflow ${moneyflow_ui_sources})
endif()

if(MONEYFLOW_BUILD_TESTS)
  enable_testing()
  file(GLOB moneyflow_test_sources CONFIGURE_DEPENDS tests/test-*.cpp)
  foreach(test_source ${moneyflow_test_sources})
    get_filename_component(test_name ${test_source} NAME_WE)
    add_executable(${test_name} ${test_source})
    target_link_libraries(${test_name} PRIVATE moneyflow_core Qt5::Test)
    # Lets tests check files shipped in the repository, e.g. examples/sample-data.json
    target_compile_definitions(${test_name} PRIVATE
      MONEYFLOW_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    moneyflow_set_warnings(${test_name})
    add_test(NAME ${test_name} COMMAND ${test_name})
    set_tests_properties(${test_name} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  endforeach()
endif()
