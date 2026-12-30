cmake_minimum_required(VERSION 3.16)
project(nexus_audio LANGUAGES CXX)

option(NEXUS_AUDIO_BUILD_TESTS "Build NEXUS AUDIO host tests" ON)

add_library(nexus_audio_core
    src/audio_engine.cpp
)
target_include_directories(nexus_audio_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_features(nexus_audio_core PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(nexus_audio_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(nexus_audio_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(NEXUS_AUDIO_BUILD_TESTS)
    enable_testing()
    add_executable(nexus_audio_engine_test tests/audio_engine_test.cpp)
    target_link_libraries(nexus_audio_engine_test PRIVATE nexus_audio_core)
    add_test(NAME nexus_audio_engine_test COMMAND nexus_audio_engine_test)

    add_executable(nexus_audio_playlist_test tests/playlist_model_test.cpp)
    target_include_directories(nexus_audio_playlist_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_playlist_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_playlist_test COMMAND nexus_audio_playlist_test)

    add_executable(nexus_audio_piano_roll_test tests/piano_roll_model_test.cpp)
    target_include_directories(nexus_audio_piano_roll_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_piano_roll_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_piano_roll_test COMMAND nexus_audio_piano_roll_test)

    add_executable(nexus_audio_fixed_history_test tests/fixed_history_test.cpp)
    target_include_directories(nexus_audio_fixed_history_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_fixed_history_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_fixed_history_test COMMAND nexus_audio_fixed_history_test)

    add_executable(nexus_audio_project_store_test tests/project_store_test.cpp)
    target_include_directories(nexus_audio_project_store_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_project_store_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_project_store_test COMMAND nexus_audio_project_store_test)

    add_executable(nexus_audio_mixer_model_test tests/mixer_model_test.cpp)
    target_include_directories(nexus_audio_mixer_model_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_mixer_model_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_mixer_model_test COMMAND nexus_audio_mixer_model_test)

    add_executable(nexus_audio_mixer_graph_test tests/mixer_graph_test.cpp)
    target_include_directories(nexus_audio_mixer_graph_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_mixer_graph_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_mixer_graph_test COMMAND nexus_audio_mixer_graph_test)

    add_executable(nexus_audio_transport_clock_test tests/transport_clock_test.cpp)
    target_include_directories(nexus_audio_transport_clock_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_transport_clock_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_transport_clock_test COMMAND nexus_audio_transport_clock_test)

    add_executable(nexus_audio_pattern_scheduler_test tests/pattern_scheduler_test.cpp)
    target_include_directories(nexus_audio_pattern_scheduler_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_pattern_scheduler_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_pattern_scheduler_test COMMAND nexus_audio_pattern_scheduler_test)

    add_executable(nexus_audio_poly_synth_test tests/poly_synth_test.cpp)
    target_include_directories(nexus_audio_poly_synth_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_poly_synth_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_poly_synth_test COMMAND nexus_audio_poly_synth_test)

    add_executable(nexus_audio_wav_reader_test tests/wav_reader_test.cpp)
    target_include_directories(nexus_audio_wav_reader_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_wav_reader_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_wav_reader_test COMMAND nexus_audio_wav_reader_test)

    add_executable(nexus_audio_ui_window_layout_test tests/ui_window_layout_test.cpp)
    target_include_directories(nexus_audio_ui_window_layout_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_ui_window_layout_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_ui_window_layout_test COMMAND nexus_audio_ui_window_layout_test)

    add_executable(nexus_audio_pattern_playback_pipeline_test tests/pattern_playback_pipeline_test.cpp)
    target_link_libraries(nexus_audio_pattern_playback_pipeline_test PRIVATE nexus_audio_core)
    target_include_directories(nexus_audio_pattern_playback_pipeline_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_pattern_playback_pipeline_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_pattern_playback_pipeline_test COMMAND nexus_audio_pattern_playback_pipeline_test)

    add_executable(nexus_audio_builtin_plugin_runtime_test tests/builtin_plugin_runtime_test.cpp)
    target_include_directories(nexus_audio_builtin_plugin_runtime_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_compile_features(nexus_audio_builtin_plugin_runtime_test PRIVATE cxx_std_17)
    add_test(NAME nexus_audio_builtin_plugin_runtime_test COMMAND nexus_audio_builtin_plugin_runtime_test)
endif()

