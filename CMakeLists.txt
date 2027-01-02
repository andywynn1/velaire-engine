cmake_minimum_required(VERSION 3.20)
project(velaire LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # lets editors find the headers

enable_testing()

# The engine library.
add_library(velaire_engine STATIC
  src/bands.cpp
  src/beat_detect.cpp
  src/chart.cpp
  src/clock.cpp
  src/fft.cpp
  src/judge.cpp
  src/matcher.cpp
  src/mixer.cpp
  src/onset.cpp
  src/player.cpp
  src/real_fft.cpp
  src/replay.cpp
  src/score.cpp
  src/song_analysis.cpp
  src/tempo_map.cpp
  src/workers.cpp
)
target_include_directories(velaire_engine PUBLIC include)
target_compile_options(velaire_engine PRIVATE -Wall -Wextra -Wpedantic)
# Song analysis can use several threads. WASM has a build of its own for that, further down.
if(NOT EMSCRIPTEN)
  find_package(Threads REQUIRED)
  target_link_libraries(velaire_engine PUBLIC Threads::Threads)
endif()

# Plays 500 made-up games and checks the results against one known number. It is
# built for your computer and for WASM, so both must give the same results.
add_executable(velaire_replay_check tests/replay_check.cpp)
target_link_libraries(velaire_replay_check PRIVATE velaire_engine)
add_test(NAME ReplayCheck COMMAND velaire_replay_check)

# Plays as many random games as you ask for. scripts/many_games.sh builds it for your
# computer and for WASM, and compares every game.
add_executable(velaire_many_games tests/many_games.cpp)
target_link_libraries(velaire_many_games PRIVATE velaire_engine)
target_compile_options(velaire_many_games PRIVATE -Wall -Wextra -Wpedantic)

# Times the server's whole check of one replay. Run it with scripts/replay_bench.sh.
add_executable(velaire_replay_bench bench/replay_bench.cpp bench/bench.cpp)
target_link_libraries(velaire_replay_bench PRIVATE velaire_engine)
target_compile_options(velaire_replay_bench PRIVATE -Wall -Wextra -Wpedantic)

# Times the engine. Run it with scripts/bench.sh, which turns optimization on.
add_executable(velaire_bench bench/main.cpp bench/bench.cpp)
target_link_libraries(velaire_bench PRIVATE velaire_engine)
target_compile_options(velaire_bench PRIVATE -Wall -Wextra -Wpedantic)

# Browser build: compile the engine to WASM and stop here. The other tests run natively.
if(EMSCRIPTEN)
  # RealFft works on four numbers at once. Every browser since Safari 16.4 (2023) can do that.
  set_source_files_properties(src/real_fft.cpp PROPERTIES COMPILE_OPTIONS -msimd128)

  # Where the .wasm files go. Point it at your web code with -DVELAIRE_WASM_DIR=...
  set(VELAIRE_WASM_DIR ${CMAKE_BINARY_DIR}/wasm CACHE PATH "Where the .wasm files go")

  target_link_options(velaire_replay_check PRIVATE -sENVIRONMENT=node)  # ctest runs it with Node
  target_link_options(velaire_bench PRIVATE -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH)
  target_link_options(velaire_many_games PRIVATE -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH)
  target_link_options(velaire_replay_bench PRIVATE -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH)

  add_executable(velaire_wasm wasm/judge_wasm.cpp wasm/game_wasm.cpp)
  target_link_libraries(velaire_wasm PRIVATE velaire_engine)
  target_link_options(velaire_wasm PRIVATE
    --no-entry          # a library of functions, so there is no main()
    -sMODULARIZE        # wrap the loader in one function
    -sEXPORT_ES6        # let TypeScript import it
    -sENVIRONMENT=web   # leave out Node support
    -sEXPORTED_RUNTIME_METHODS=HEAPU8  # let TypeScript copy replay bytes out
  )
  # Writes velaire.js and velaire.wasm.
  set_target_properties(velaire_wasm PROPERTIES
    OUTPUT_NAME velaire
    RUNTIME_OUTPUT_DIRECTORY ${VELAIRE_WASM_DIR}
  )

  # A second, smaller WASM file for the audio thread. That thread can't use the
  # loader above, so this one is plain WASM with no JavaScript around it.
  add_executable(velaire_player_wasm wasm/player_wasm.cpp)
  target_link_libraries(velaire_player_wasm PRIVATE velaire_engine)
  target_link_options(velaire_player_wasm PRIVATE
    --no-entry
    -sSTANDALONE_WASM
    -sALLOW_MEMORY_GROWTH     # songs are big: about 23 MB per minute
    -sMAXIMUM_MEMORY=1gb
  )
  set_target_properties(velaire_player_wasm PROPERTIES
    OUTPUT_NAME velaire_player
    SUFFIX .wasm
    RUNTIME_OUTPUT_DIRECTORY ${VELAIRE_WASM_DIR}
  )

  # Listens to whole songs in a worker next to the page: the BPM, and the bands for the lights.
  add_executable(velaire_beat_wasm wasm/beat_wasm.cpp)
  target_link_libraries(velaire_beat_wasm PRIVATE velaire_engine)
  target_link_options(velaire_beat_wasm PRIVATE
    --no-entry
    -sSTANDALONE_WASM
    -sALLOW_MEMORY_GROWTH     # one channel is about 11 MB per minute
    -sMAXIMUM_MEMORY=1gb
  )
  set_target_properties(velaire_beat_wasm PROPERTIES
    OUTPUT_NAME velaire_beat
    SUFFIX .wasm
    RUNTIME_OUTPUT_DIRECTORY ${VELAIRE_WASM_DIR}
  )

  # The same again, but it can use several threads. Each one is a worker of its own, and
  # velaire_beat_threads.js starts them. All threads share one memory, so every file has to be
  # compiled with -pthread. That is why it doesn't link velaire_engine.
  add_executable(velaire_beat_threads_wasm wasm/beat_wasm.cpp
    src/bands.cpp src/beat_detect.cpp src/fft.cpp src/onset.cpp src/real_fft.cpp
    src/song_analysis.cpp src/tempo_map.cpp src/workers.cpp)
  target_include_directories(velaire_beat_threads_wasm PRIVATE include)
  target_compile_options(velaire_beat_threads_wasm PRIVATE -Wall -Wextra -Wpedantic -pthread)
  target_link_options(velaire_beat_threads_wasm PRIVATE
    -pthread
    --no-entry
    -sMODULARIZE
    -sEXPORT_ES6
    -sENVIRONMENT=worker
    -sALLOW_MEMORY_GROWTH
    -sINITIAL_MEMORY=16mb     # this and the maximum must match the memory that the page makes
    -sMAXIMUM_MEMORY=1gb
    -sPTHREAD_POOL_SIZE=Module.helpers  # starts them before the C++ has to wait for them
    -sINCOMING_MODULE_JS_API=mainScriptUrlOrBlob,locateFile,wasmMemory
    -Wno-pthreads-mem-growth  # about slow JavaScript access, and only the C++ reads much
  )
  set_target_properties(velaire_beat_threads_wasm PROPERTIES
    OUTPUT_NAME velaire_beat_threads
    RUNTIME_OUTPUT_DIRECTORY ${VELAIRE_WASM_DIR}
  )

  # The score check for the server. Plain WASM again, so it runs on Cloudflare.
  add_executable(velaire_verify_wasm wasm/verify_wasm.cpp)
  target_link_libraries(velaire_verify_wasm PRIVATE velaire_engine)
  target_link_options(velaire_verify_wasm PRIVATE
    --no-entry
    -sSTANDALONE_WASM
    -sALLOW_MEMORY_GROWTH
    -sMAXIMUM_MEMORY=64mb     # a Cloudflare Worker gets 128 MB for everything
  )
  set_target_properties(velaire_verify_wasm PROPERTIES
    OUTPUT_NAME velaire_verify
    SUFFIX .wasm
    RUNTIME_OUTPUT_DIRECTORY ${VELAIRE_WASM_DIR}
  )

  # The same player again, on memory that the page and the audio thread share.
  # Shared memory needs every file compiled with -matomics, so this one compiles
  # the engine files it uses itself instead of linking velaire_engine.
  add_executable(velaire_player_shared_wasm wasm/player_wasm.cpp src/mixer.cpp src/player.cpp)
  target_include_directories(velaire_player_shared_wasm PRIVATE include)
  target_compile_options(velaire_player_shared_wasm PRIVATE
    -Wall -Wextra -Wpedantic -matomics -mbulk-memory)
  target_link_options(velaire_player_shared_wasm PRIVATE
    --no-entry
    -sSTANDALONE_WASM
    -sSHARED_MEMORY
    -sIMPORTED_MEMORY         # the page makes the memory and gives it to both
    -sALLOW_MEMORY_GROWTH
    -sINITIAL_MEMORY=16mb     # the page must make the memory with the same two sizes
    -sMAXIMUM_MEMORY=1gb
    -Wl,--export=_emscripten_stack_restore  # lets the audio thread switch to its own stack
  )
  set_target_properties(velaire_player_shared_wasm PROPERTIES
    OUTPUT_NAME velaire_player_shared
    SUFFIX .wasm
    RUNTIME_OUTPUT_DIRECTORY ${VELAIRE_WASM_DIR}
  )
  return()
endif()

# Feeds broken replay files to the engine, with checks for bad memory use and undefined
# behavior. Run it with scripts/fuzz.sh. This build makes only the fuzzer.
option(VELAIRE_FUZZ "Build the replay fuzzer and nothing else" OFF)
if(VELAIRE_FUZZ)
  set(rules src/chart.cpp src/judge.cpp src/matcher.cpp src/replay.cpp src/score.cpp)
  add_executable(velaire_fuzz_replay fuzz/fuzz_main.cpp fuzz/replay_fuzz.cpp ${rules})
  target_include_directories(velaire_fuzz_replay PRIVATE include)
  target_compile_options(velaire_fuzz_replay PRIVATE -Wall -Wextra -O1 -g
    -fsanitize=address,undefined -fno-sanitize-recover=all)
  target_link_options(velaire_fuzz_replay PRIVATE -fsanitize=address,undefined)
  # Only the engine's own branches count as new paths, not the fuzzer's.
  if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(${rules} PROPERTIES COMPILE_OPTIONS -fsanitize-coverage=trace-pc)
  else()
    set_source_files_properties(${rules} PROPERTIES COMPILE_OPTIONS -fsanitize-coverage=edge,trace-pc-guard)
  endif()
  return()
endif()

# Download GoogleTest at a fixed version.
include(FetchContent)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG        063de7e9578f82b369302001269680b4b1553359  # v1.18.0
)
FetchContent_MakeAvailable(googletest)

# The parts of the native program that don't need a Mac, so Linux can test them too.
add_library(velaire_live STATIC native/live_mixer.cpp native/tick.cpp)
target_include_directories(velaire_live PUBLIC native)
target_link_libraries(velaire_live PUBLIC velaire_engine)
target_compile_options(velaire_live PRIVATE -Wall -Wextra -Wpedantic)

# The engine as a Mac program, with sound straight from CoreAudio. Run it with scripts/native.sh.
if(APPLE)
  enable_language(OBJCXX)
  add_executable(velaire_native
    native/main.cpp native/mac_audio.cpp native/key_window.mm native/mic_permission.mm bench/bench.cpp)
  target_include_directories(velaire_native PRIVATE bench)
  target_compile_options(velaire_native PRIVATE -Wall -Wextra)
  set_source_files_properties(native/key_window.mm native/mic_permission.mm
    PROPERTIES COMPILE_OPTIONS -fobjc-arc)
  target_link_libraries(velaire_native PRIVATE velaire_live
    "-framework AVFoundation" "-framework AudioToolbox" "-framework Cocoa" "-framework CoreAudio" "-framework CoreFoundation")
endif()

# The test program: our tests + the engine + GoogleTest's main().
add_executable(velaire_tests
  bench/bench.cpp
  tests/bands_test.cpp
  tests/beat_detect_test.cpp
  tests/bench_test.cpp
  tests/chart_test.cpp
  tests/clock_test.cpp
  tests/fft_test.cpp
  tests/hold_test.cpp
  tests/judge_test.cpp
  tests/live_mixer_test.cpp
  tests/matcher_test.cpp
  tests/mixer_test.cpp
  tests/onset_test.cpp
  tests/player_test.cpp
  tests/replay_test.cpp
  tests/ring_buffer_test.cpp
  tests/score_test.cpp
  tests/song_analysis_test.cpp
  tests/tempo_map_test.cpp
  tests/workers_test.cpp
)
target_include_directories(velaire_tests PRIVATE bench)
target_link_libraries(velaire_tests PRIVATE velaire_live GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(velaire_tests)

# Finds the beat of one song. scripts/beat_test.py compares it with osu! maps.
add_executable(velaire_beat_check bench/beat_check.cpp)
target_link_libraries(velaire_beat_check PRIVATE velaire_engine)
target_compile_options(velaire_beat_check PRIVATE -Wall -Wextra -Wpedantic)

# Times the ring buffer against a queue with a mutex. Run it with scripts/ring_bench.sh.
add_executable(velaire_ring_bench bench/ring_bench.cpp bench/bench.cpp)
target_link_libraries(velaire_ring_bench PRIVATE velaire_engine)
target_compile_options(velaire_ring_bench PRIVATE -Wall -Wextra -Wpedantic)

# Times the analysis of whole songs on 1, 2, 4 threads and so on. scripts/analysis_bench.sh runs it.
add_executable(velaire_analysis_bench bench/analysis_bench.cpp bench/bench.cpp)
target_link_libraries(velaire_analysis_bench PRIVATE velaire_engine)
target_compile_options(velaire_analysis_bench PRIVATE -Wall -Wextra -Wpedantic)

# A separate program, because it replaces new and delete for everything in it.
add_executable(velaire_alloc_tests
  tests/alloc_counter.cpp
  tests/alloc_test.cpp
)
target_link_libraries(velaire_alloc_tests PRIVATE velaire_live GTest::gtest_main)
gtest_discover_tests(velaire_alloc_tests)
