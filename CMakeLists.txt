cmake_minimum_required(VERSION 3.20)
project(scsp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# GUI settings
option(SCSP_BUILD_GUI "Build Qt GUI interface" ON)
option(SCSP_BUILD_TESTS "Build test targets" ON)

# Set Qt6 path (allow override from command line/cache)
if(NOT DEFINED Qt6_DIR)
  if(EXISTS "E:/Qt/6.10.0/mingw_64/lib/cmake/Qt6")
    set(Qt6_DIR "E:/Qt/6.10.0/mingw_64/lib/cmake/Qt6")
  elseif(EXISTS "D:/Qt/6.10.2/msvc2022_64/lib/cmake/Qt6")
    set(Qt6_DIR "D:/Qt/6.10.2/msvc2022_64/lib/cmake/Qt6")
  endif()
endif()

if(SCSP_BUILD_GUI)
    # Qt settings
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTORCC ON)
    set(CMAKE_AUTOUIC ON)

    find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Charts Quick Qml Quick3D QuickWidgets)
    find_package(Qt6 QUIET COMPONENTS WebEngineWidgets)

endif()

# ---- 先创建主目标，再对其设置属性 ----
# Create core library
add_library(scsp_core STATIC
  src/core/constants.h
  src/core/types.h
  src/core/vec3.h
  src/core/mat.h
  src/core/time.cpp
  src/core/time.h
  src/core/wgs84.cpp
  src/core/wgs84.h
  src/core/frames.cpp
  src/core/frames.h
  src/core/orbit.cpp
  src/core/orbit.h
  src/core/thread_pool.cpp
  src/core/thread_pool.h
  src/core/service_registry.cpp
  src/core/service_registry.h

  src/dynamics/models.h
  src/dynamics/two_body.cpp
  src/dynamics/j2.cpp
  src/dynamics/cr3bp.cpp
  src/dynamics/sgp4_wrapper.cpp
  src/dynamics/sgp4_wrapper.h

  src/sim/integrators.cpp
  src/sim/integrators.h
  src/sim/simulator.cpp
  src/sim/simulator.h
  src/sim/maneuver.cpp
  src/sim/maneuver.h

  src/analysis/visibility.cpp
  src/analysis/visibility.h
  src/analysis/coverage.cpp
  src/analysis/coverage.h
  src/analysis/dop.cpp
  src/analysis/dop.h

  src/io/tle.cpp
  src/io/tle.h
  src/io/csv.cpp
  src/io/csv.h
  src/io/fs.cpp
  src/io/fs.h

  src/report/report.cpp
  src/report/report.h
  src/viz/geojson.cpp
  src/viz/geojson.h
  src/viz/czml.cpp
  src/viz/czml.h

  src/app/scenario_loader.cpp
  src/app/scenario_loader.h
  src/app/gui_dto.h
  src/app/job_api.cpp
  src/app/job_api.h
  src/app/gui_backend.cpp
  src/app/gui_backend.h
)

target_include_directories(scsp_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Create command-line executable
add_executable(scsp
  src/main.cpp
  src/app/cli.cpp
  src/app/cli.h
)

target_link_libraries(scsp PRIVATE scsp_core)

target_include_directories(scsp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(WIN32)
  add_executable(scsp_job_service
    src/app/job_service_main.cpp
  )
  target_link_libraries(scsp_job_service PRIVATE scsp_core ws2_32)
  target_include_directories(scsp_job_service PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

  if(SCSP_BUILD_TESTS)
    enable_testing()
    add_executable(scsp_jobs_api_contract_test
      src/tests/jobs_api_contract_test.cpp
    )
    target_link_libraries(scsp_jobs_api_contract_test PRIVATE winhttp)
    target_include_directories(scsp_jobs_api_contract_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(
      NAME jobs_api_contract_v1
      COMMAND scsp_jobs_api_contract_test $<TARGET_FILE:scsp_job_service>
    )
  endif()
endif()

# ---- SGP4：在目标创建之后再配置 ----
option(SCSP_ENABLE_SGP4 "Enable SGP4 TLE propagation" ON)
if(SCSP_ENABLE_SGP4)
  # 使用 third_party 中的 libsgp4（创建 sgp4 静态库目标）
  add_subdirectory(third_party/sgp4/libsgp4)
  target_compile_definitions(scsp_core PRIVATE SCSP_ENABLE_SGP4=1)
  target_include_directories(scsp_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sgp4/libsgp4)
  target_link_libraries(scsp_core PRIVATE sgp4)
else()
  target_compile_definitions(scsp_core PRIVATE SCSP_ENABLE_SGP4=0)
endif()

if(WIN32)
  target_link_libraries(scsp_core PRIVATE winhttp)
endif()

if(SCSP_BUILD_GUI)
    # Create GUI executable
    add_executable(scsp_gui
      src/gui/main_gui.cpp
      src/gui/main_window.cpp
      src/gui/main_window.h
      src/gui/visualization_2d.cpp
      src/gui/visualization_2d.h
      src/gui/visualization_3d.cpp
      src/gui/visualization_3d.h
      src/gui/charts.cpp
      src/gui/charts.h
      src/gui/report_viewer.cpp
      src/gui/report_viewer.h
      src/gui/view_models.h
      src/gui/gui_qml.qrc
      src/gui/qml/OrbitView.qml
    )

    # Link Qt libraries to GUI executable
    target_link_libraries(scsp_gui PRIVATE
      scsp_core
      Qt6::Core
      Qt6::Gui
      Qt6::Widgets
      Qt6::Charts
      Qt6::Quick
      Qt6::Qml
      Qt6::Quick3D
      Qt6::QuickWidgets
    )
    if(TARGET Qt6::WebEngineWidgets)
      target_link_libraries(scsp_gui PRIVATE Qt6::WebEngineWidgets)
      target_compile_definitions(scsp_gui PRIVATE SCSP_USE_WEBENGINE=1)
    else()
      target_compile_definitions(scsp_gui PRIVATE SCSP_USE_WEBENGINE=0)
    endif()

    target_include_directories(scsp_gui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
endif()

if(MSVC)
  target_compile_options(scsp PRIVATE /W4 /permissive- /utf-8)
  target_compile_options(scsp_core PRIVATE /W4 /permissive- /utf-8)
  if(SCSP_BUILD_GUI)
    target_compile_options(scsp_gui PRIVATE /W4 /permissive- /utf-8)
  endif()
else()
  target_compile_options(scsp PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(scsp_core PRIVATE -Wall -Wextra -Wpedantic)
  if(SCSP_BUILD_GUI)
    target_compile_options(scsp_gui PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()
