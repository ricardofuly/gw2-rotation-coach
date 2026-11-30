cmake_minimum_required(VERSION 3.25)
project(RotationCoach VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # static CRT: no VC redist needed

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)  # miniz/doctest declare old cmake_minimum_required
include(FetchContent)
FetchContent_Declare(json URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_Declare(miniz GIT_REPOSITORY https://github.com/richgel999/miniz.git GIT_TAG 3.0.2)
FetchContent_Declare(doctest GIT_REPOSITORY https://github.com/doctest/doctest.git GIT_TAG v2.4.11)
FetchContent_Declare(imgui GIT_REPOSITORY https://github.com/RaidcoreGG/imgui18000.git
                     GIT_TAG 58075c4414b985b352d10718b02a8c43f25efd7c)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(json miniz doctest)
FetchContent_GetProperties(imgui)
if(NOT imgui_POPULATED)
  FetchContent_Populate(imgui)
endif()

# ---- core: pure C++, no Windows/Nexus/ArcDPS/ImGui ----
file(GLOB CORE_SRC CONFIGURE_DEPENDS core/*.cpp)
add_library(rc_core STATIC ${CORE_SRC})
target_include_directories(rc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(rc_core PUBLIC nlohmann_json::nlohmann_json PRIVATE miniz)

# ---- plugin sources that are pure logic, also compiled into the tests ----
set(PLUGIN_TESTABLE_SRC
  plugin/arc_adapter.cpp plugin/mumble_spec.cpp plugin/rotation_store.cpp plugin/skill_db.cpp
  plugin/settings.cpp plugin/i18n.cpp plugin/worker.cpp plugin/keys.cpp plugin/clock_sync.cpp plugin/game_binds.cpp)

# ---- tests ----
file(GLOB TEST_SRC CONFIGURE_DEPENDS tests/*.cpp)
add_executable(rc_tests ${TEST_SRC} ${PLUGIN_TESTABLE_SRC})
target_link_libraries(rc_tests PRIVATE rc_core doctest::doctest miniz)
if(MSVC)
  target_compile_options(rc_tests PRIVATE /wd5285)  # doctest specializes std::tuple
endif()
target_compile_definitions(rc_tests PRIVATE RC_TESTDATA="${CMAKE_CURRENT_SOURCE_DIR}/../schema/testdata")
target_include_directories(rc_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party ${CMAKE_CURRENT_SOURCE_DIR}/plugin)
target_compile_definitions(rc_tests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

# ---- plugin DLL ----
if(WIN32)
  add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp)
  target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR})

  file(GLOB PLUGIN_SRC CONFIGURE_DEPENDS plugin/*.cpp)
  add_library(RotationCoach SHARED ${PLUGIN_SRC})
  target_include_directories(RotationCoach PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party ${CMAKE_CURRENT_SOURCE_DIR}/plugin)
  target_link_libraries(RotationCoach PRIVATE rc_core imgui winhttp winmm)
  target_compile_definitions(RotationCoach PRIVATE
    RC_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} RC_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    RC_VERSION_PATCH=${PROJECT_VERSION_PATCH} WIN32_LEAN_AND_MEAN NOMINMAX)
endif()
