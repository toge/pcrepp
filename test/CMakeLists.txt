if(NOT PCREPP_BUILD_TESTS)
  return()
endif()

# WASI ターゲットは wasm を直接実行できないため、wasmtime 経由で実行する。
# (CMAKE_CROSSCOMPILING_EMULATOR は add_executable より前に設定する必要がある。
#  wasmtime 自体はテスト実行時に PATH 上にあればよく、configure 時には不要)
if(CMAKE_SYSTEM_NAME STREQUAL "WASI")
  set(CMAKE_CROSSCOMPILING_EMULATOR wasmtime)
endif()

# 例外なしビルドのスモークテスト (wasip1 CI 向け。Catch2 不要)
add_executable(smoke_wasi_minimal smoke_wasi_minimal.cpp)
target_link_libraries(smoke_wasi_minimal PRIVATE pcrepp)
target_compile_features(smoke_wasi_minimal PRIVATE cxx_std_23)
target_compile_options(smoke_wasi_minimal PRIVATE $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fno-exceptions>)
add_test(NAME smoke_wasi_minimal COMMAND smoke_wasi_minimal)

# Catch2 は wasm32-wasip1 に対応していないため、wasip1 ターゲットでは
# smoke_wasi_minimal のみビルドして early return する。
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "wasm32")
  return()
endif()

# README の「使い方」完全サンプルを抽出してコンパイル・実行検証する
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/README.md")
file(READ "${PROJECT_SOURCE_DIR}/README.md" _readme_content)
string(FIND "${_readme_content}" "## 使い方" _usage_pos)
if(_usage_pos EQUAL -1)
  message(FATAL_ERROR "README.md: '## 使い方' section not found")
endif()
string(SUBSTRING "${_readme_content}" ${_usage_pos} -1 _usage_section)
string(FIND "${_usage_section}" "\n### " _next_section_pos)
if(NOT _next_section_pos EQUAL -1)
  string(SUBSTRING "${_usage_section}" 0 ${_next_section_pos} _usage_section)
endif()
string(REGEX MATCH "```cpp\n([^`]*)\n```" _readme_example_match "${_usage_section}")
if(NOT _readme_example_match)
  message(FATAL_ERROR "README.md: usage C++ example not found")
endif()
set(_readme_example_src "${CMAKE_CURRENT_BINARY_DIR}/readme_example.cpp")
file(WRITE "${_readme_example_src}" "${CMAKE_MATCH_1}\n")
add_executable(readme_example "${_readme_example_src}")
target_link_libraries(readme_example PRIVATE pcrepp)
target_compile_features(readme_example PRIVATE cxx_std_23)
target_compile_options(readme_example PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME readme_example COMMAND readme_example)

find_package(Catch2 REQUIRED CONFIG)
find_package(frozenchars CONFIG)   # 任意依存 (見つからない場合は frozenchars 連携テストをスキップ)

file(GLOB test_src CONFIGURE_DEPENDS test_*.cpp)
list(FILTER test_src EXCLUDE REGEX "test_glaze\\.cpp$")
list(FILTER test_src EXCLUDE REGEX "smoke_.*\\.cpp$")

if(EMSCRIPTEN)
  # Emscripten: vcpkg がインストールした Catch2 静的ライブラリは
  # -sNO_DISABLE_EXCEPTION_CATCHING なしでコンパイルされているため、
  # Catch2 の例外翻訳関数 (translateActiveException / handleExceptionMatchExpr) が
  # 正しく動作しない。ここでは Catch2 のソースをアマルガメーションファイル経由で
  # 再コンパイルすることで、例外サポートを有効にする。
  include(FetchContent)
  FetchContent_Declare(
    catch2_emscripten
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.15.1
    GIT_SHALLOW TRUE
    SOURCE_DIR ${CMAKE_CURRENT_BINARY_DIR}/catch2_emscripten-src
  )
  FetchContent_GetProperties(catch2_emscripten)
  if(NOT catch2_emscripten_POPULATED)
    FetchContent_Populate(catch2_emscripten)
  endif()
  add_library(catch2_emscripten_core STATIC
    "${catch2_emscripten_SOURCE_DIR}/extras/catch_amalgamated.cpp"
  )
  target_include_directories(catch2_emscripten_core
    BEFORE PUBLIC
      "${catch2_emscripten_SOURCE_DIR}/extras"
  )
  target_compile_options(catch2_emscripten_core
    PRIVATE "-sNO_DISABLE_EXCEPTION_CATCHING"
  )
  target_compile_features(catch2_emscripten_core PRIVATE cxx_std_17)
  target_link_options(catch2_emscripten_core
    INTERFACE "-sNO_DISABLE_EXCEPTION_CATCHING"
  )

  # Catch2::Catch2WithMain は Catch2::Catch2 に依存するため使えない。
  # 代わりに em_catch2_main.cpp が main() を提供する。
  list(APPEND test_src em_catch2_main.cpp)
  set(_catch2_targets catch2_emscripten_core)
else()
  set(_catch2_targets Catch2::Catch2WithMain)
endif()

add_executable(all_test ${test_src})

if(frozenchars_FOUND)
  target_link_libraries(all_test PRIVATE pcrepp ${_catch2_targets} frozenchars::frozenchars)
  target_compile_definitions(all_test PRIVATE PCREPP_TEST_HAS_FROZENCHARS=1)
else()
  target_link_libraries(all_test PRIVATE pcrepp ${_catch2_targets})
  target_compile_definitions(all_test PRIVATE PCREPP_TEST_HAS_FROZENCHARS=0)
endif()

if(EMSCRIPTEN)
  target_compile_options(all_test PRIVATE "-sNO_DISABLE_EXCEPTION_CATCHING")
endif()

target_include_directories(all_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(all_test PRIVATE PCREPP_ENABLE_TEST_HOOKS=1)
target_compile_features(all_test PRIVATE cxx_std_23)
add_test(NAME all_test COMMAND all_test)

if(WITH_GLAZE)
  add_executable(test_glaze test_glaze.cpp)
  target_link_libraries(test_glaze PRIVATE pcrepp ${_catch2_targets} glaze::glaze)
  target_include_directories(test_glaze PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_features(test_glaze PRIVATE cxx_std_23)
  add_test(NAME test_glaze COMMAND test_glaze)
endif()

# consumer_smoke は CMake configure+build+install を複数回実行するため重い (1 回あたり数分)。
# 既定では無効とし、CI (linux-gcc ジョブ) と明示的に有効化した環境でのみ実行する。
option(PCREPP_ENABLE_CONSUMER_SMOKE "Run the slow consumer subproject/install smoke test in CTest" OFF)
if(PCREPP_ENABLE_CONSUMER_SMOKE)
  add_test(
    NAME consumer_smoke
    COMMAND ${CMAKE_COMMAND}
      -DVCPKG_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/run_consumer_smoke.cmake
  )
endif()
