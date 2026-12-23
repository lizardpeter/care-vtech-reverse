cmake_minimum_required(VERSION 3.30)
project(care_bears_reconstruction LANGUAGES CXX)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Header-only diagnostics can build even while the original-call generator
# and the complete runtime library are being reconstructed.
option(CARE_DIAGNOSTICS_ONLY "Build only independent native diagnostics" OFF)
include(CTest)
# Release CI must execute assert-based tests rather than optimizing away
# checks (including test operations embedded in assert expressions).
function(care_enable_test_assertions)
  get_property(care_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
  foreach(care_target IN LISTS care_targets)
    if(care_target MATCHES "_tests$")
      if(MSVC)
        target_compile_options(${care_target} PRIVATE /UNDEBUG)
      else()
        target_compile_options(${care_target} PRIVATE -UNDEBUG)
      endif()
    endif()
  endforeach()
endfunction()
add_executable(care_menu_probe src/app/care_menu_probe.cpp)
target_include_directories(care_menu_probe PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
option(CARE_X11_MENU_WINDOW "Build interactive X11 menu reconstruction when available" ON)
if(CARE_X11_MENU_WINDOW AND UNIX AND NOT APPLE)
  find_package(X11 QUIET)
  if(X11_FOUND)
    add_executable(care_menu_window src/app/care_menu_window.cpp)
    target_include_directories(care_menu_window PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(care_menu_window PRIVATE X11::X11 ${CMAKE_DL_LIBS})
  endif()
endif()
option(CARE_WINDOWS_MENU_WINDOW "Build native Windows menu/gameplay diagnostic" ON)
if(WIN32 AND CARE_WINDOWS_MENU_WINDOW)
  add_executable(care_menu_windows WIN32 src/app/care_menu_windows.cpp)
  target_include_directories(care_menu_windows PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
  target_compile_definitions(care_menu_windows PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
  target_link_libraries(care_menu_windows PRIVATE user32 gdi32 ole32 uuid comdlg32 shell32)
  if(MINGW)
    target_link_options(care_menu_windows PRIVATE -municode -static -static-libgcc -static-libstdc++)
  elseif(MSVC)
    set_property(TARGET care_menu_windows PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
  if(BUILD_TESTING)
    add_test(NAME care_windows_gdi_self_test COMMAND care_menu_windows --self-test)
  endif()
endif()
add_executable(care_scene_probe src/app/care_scene_probe.cpp)
target_include_directories(care_scene_probe PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
add_executable(care_frame_probe src/app/care_frame_probe.cpp)
target_include_directories(care_frame_probe PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(BUILD_TESTING)
  foreach(test IN ITEMS learning_adventure_selector_tests retail_menu_native_tests retail_scene_transfer_tests retail_frame_binding_tests retail_color_state_timeline_tests host_menu_presentation_tests retail_camera_position_tests)
    add_executable(${test} tests/${test}.cpp)
    target_include_directories(${test} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME ${test} COMMAND ${test})
  endforeach()
  add_test(NAME retail_native_menu_probe_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_native_menu_probe.py" "$<TARGET_FILE:care_menu_probe>")
  add_test(NAME retail_native_frame_probe_cli COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_native_frame_probe.py" "$<TARGET_FILE:care_frame_probe>")
  set(CARE_RETAIL_ROM "" CACHE FILEPATH "Optional verified assembled Care Bears cartridge")
  if(CARE_RETAIL_ROM)
    add_test(NAME host_menu_presentation_retail COMMAND host_menu_presentation_tests "${CARE_RETAIL_ROM}")
    if(TARGET care_menu_windows)
      add_test(NAME care_windows_retail_integration COMMAND care_menu_windows --rom-self-test "${CARE_RETAIL_ROM}")
      set_tests_properties(care_windows_retail_integration PROPERTIES TIMEOUT 120)
    endif()
    add_executable(retail_native_pcm_tests tests/retail_native_pcm_tests.cpp)
    target_include_directories(retail_native_pcm_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME retail_native_pcm COMMAND retail_native_pcm_tests "${CARE_RETAIL_ROM}")
    add_executable(native_runtime_audio_tests tests/native_runtime_audio_tests.cpp)
    target_include_directories(native_runtime_audio_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME native_runtime_audio COMMAND native_runtime_audio_tests "${CARE_RETAIL_ROM}")
    add_executable(retail_timed_scene_tests tests/retail_timed_scene_tests.cpp)
    target_include_directories(retail_timed_scene_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME retail_timed_scene COMMAND retail_timed_scene_tests "${CARE_RETAIL_ROM}")
    add_executable(retail_color_timeline_tests tests/retail_color_timeline_tests.cpp)
    target_include_directories(retail_color_timeline_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME retail_color_timeline COMMAND retail_color_timeline_tests "${CARE_RETAIL_ROM}")
    add_executable(retail_color_champion_tests tests/retail_color_champion_tests.cpp)
    target_include_directories(retail_color_champion_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME retail_color_champion COMMAND retail_color_champion_tests "${CARE_RETAIL_ROM}")
    add_executable(retail_menu_session_tests tests/retail_menu_session_tests.cpp)
    target_include_directories(retail_menu_session_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME retail_menu_session COMMAND retail_menu_session_tests "${CARE_RETAIL_ROM}")
    add_test(NAME retail_original_menu_and_scenes COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_retail_menu_and_scenes.py"
      "$<TARGET_FILE:care_menu_probe>" "$<TARGET_FILE:care_scene_probe>" "${CARE_RETAIL_ROM}")
  endif()
endif()
if(CARE_DIAGNOSTICS_ONLY)
  if(BUILD_TESTING)
    care_enable_test_assertions()
  endif()
  return()
endif()

add_library(care_runtime STATIC
  src/graphics/RetailGraphicsServices.cpp
  src/audio/RetailEffectScheduler.cpp
  src/audio/RetailPhysicalVoices.cpp
  src/audio/RetailVoiceAllocator.cpp
  src/audio/RetailSamplePlayback.cpp
  src/audio/RetailAudioSequences.cpp
  src/activities/ShapeSorterRuntime.cpp
  src/runtime/RetailMassBatch.cpp
  src/runtime/RetailLinkedPrimitives.cpp
  src/runtime/RetailEvidenceBatch.cpp
  src/runtime/RetailExtendedBatch.cpp
  src/runtime/RetailResourceDecode.cpp
  src/runtime/RetailObjectHeap.cpp
  src/runtime/RetailObjectServices.cpp
  src/runtime/RetailObjectRegistry.cpp
  src/runtime/RetailEventIteration.cpp
  src/runtime/RetailEventQueue.cpp
  src/runtime/RetailHardwareLeafBatch.cpp
  src/platform/RetailWordOperations.cpp
  src/runtime/RetailDirectBatch.cpp
  src/runtime/RetailDelegateBatch.cpp
  src/runtime/RetailNativeRouter.cpp
  src/runtime/RetailGameplayPrimitives.cpp
)
target_include_directories(care_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(care_runtime PUBLIC cxx_std_26)


# Source-proven Ghidra functions only; no stubs or packet models.
set(CARE_GHIDRA_CORPUS "${CMAKE_CURRENT_SOURCE_DIR}/analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz")
set(CARE_GHIDRA_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/care-ghidra-generated")
set(CARE_GHIDRA_GENERATOR "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_ghidra_simple_cpp.py")
# The generator reserves addresses from native source definitions and selected
# headers. Reconfigure when a definition is added, removed, or edited so an
# incremental build never retains stale generated bodies for promoted functions.
file(GLOB_RECURSE CARE_GHIDRA_NATIVE_INPUTS CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp"
)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  ${CARE_GHIDRA_NATIVE_INPUTS}
  "${CARE_GHIDRA_CORPUS}" "${CARE_GHIDRA_GENERATOR}"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_ghidra_scalar_cpp.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/native_source_registry.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_ghidra_call_cpp.py"
)
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CARE_GHIDRA_GENERATOR}"
    "${CARE_GHIDRA_CORPUS}" "${CMAKE_CURRENT_SOURCE_DIR}" "${CARE_GHIDRA_GENERATED}"
  RESULT_VARIABLE CARE_GHIDRA_GENERATE_RESULT
  OUTPUT_VARIABLE CARE_GHIDRA_GENERATE_LOG
  ERROR_VARIABLE CARE_GHIDRA_GENERATE_ERROR
)
if(NOT CARE_GHIDRA_GENERATE_RESULT EQUAL 0)
  message(FATAL_ERROR "Care Bears Ghidra source generation failed: ${CARE_GHIDRA_GENERATE_ERROR}")
endif()
message(STATUS "${CARE_GHIDRA_GENERATE_LOG}")
target_sources(care_runtime PRIVATE "${CARE_GHIDRA_GENERATED}/RetailBulkReconstruction.cpp")
target_include_directories(care_runtime PUBLIC "${CARE_GHIDRA_GENERATED}/include")

add_executable(care_native src/app/care_native.cpp)
target_link_libraries(care_native PRIVATE care_runtime)
if(TARGET care_menu_window)
  add_executable(care_native_window src/app/care_native_window.cpp)
  target_link_libraries(care_native_window PRIVATE care_runtime X11::X11 ${CMAKE_DL_LIBS})
endif()
if(WIN32 AND CARE_WINDOWS_MENU_WINDOW)
  add_executable(care_native_windows WIN32 src/app/care_native_windows.cpp)
  target_compile_definitions(care_native_windows PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
  target_link_libraries(care_native_windows PRIVATE care_runtime user32 gdi32 ole32 uuid comdlg32 shell32)
  if(MINGW)
    target_link_options(care_native_windows PRIVATE -municode -static -static-libgcc -static-libstdc++)
  elseif(MSVC)
    set_property(TARGET care_native_windows care_runtime PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  endif()
  if(BUILD_TESTING)
    add_test(NAME care_native_windows_gdi COMMAND care_native_windows --self-test)
    if(CARE_RETAIL_ROM)
      add_test(NAME care_native_windows_rom COMMAND care_native_windows --rom-self-test "${CARE_RETAIL_ROM}")
      set_tests_properties(care_native_windows_rom PROPERTIES TIMEOUT 120)
    endif()
  endif()
endif()

if(BUILD_TESTING)
  add_test(NAME ghidra_call_compiler_tests
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/test_ghidra_call_compiler.py")
  add_executable(retail_native_startup_router_tests tests/retail_native_startup_router_tests.cpp)
  target_link_libraries(retail_native_startup_router_tests PRIVATE care_runtime)
  add_test(NAME retail_native_startup_router_tests COMMAND retail_native_startup_router_tests)
  add_executable(retail_video_startup_tests tests/retail_video_startup_tests.cpp)
  target_link_libraries(retail_video_startup_tests PRIVATE care_runtime)
  add_test(NAME retail_video_startup_tests COMMAND retail_video_startup_tests)
  if(CARE_RETAIL_ROM)
    add_executable(retail_boot_original_tests tests/retail_boot_original_tests.cpp)
    target_link_libraries(retail_boot_original_tests PRIVATE care_runtime)
    add_test(NAME retail_boot_original COMMAND retail_boot_original_tests "${CARE_RETAIL_ROM}")
  endif()

  add_executable(retail_shared_heap_tests tests/retail_shared_heap_tests.cpp)
  target_link_libraries(retail_shared_heap_tests PRIVATE care_runtime)
  add_test(NAME retail_shared_heap_tests COMMAND retail_shared_heap_tests)
  add_executable(retail_raw_registry_tests tests/retail_raw_registry_tests.cpp)
  target_link_libraries(retail_raw_registry_tests PRIVATE care_runtime)
  add_test(NAME retail_raw_registry_tests COMMAND retail_raw_registry_tests)
  add_executable(retail_event_step_tests tests/retail_event_step_tests.cpp)
  target_link_libraries(retail_event_step_tests PRIVATE care_runtime)
  add_test(NAME retail_event_step_tests COMMAND retail_event_step_tests)
  add_executable(retail_native_event_dispatch_tests tests/retail_native_event_dispatch_tests.cpp)
  target_link_libraries(retail_native_event_dispatch_tests PRIVATE care_runtime)
  add_test(NAME retail_native_event_dispatch_tests COMMAND retail_native_event_dispatch_tests)

  add_executable(retail_startup_core_tests tests/retail_startup_core_tests.cpp)
  target_link_libraries(retail_startup_core_tests PRIVATE care_runtime)
  add_test(NAME retail_startup_core_tests COMMAND retail_startup_core_tests)
  add_executable(retail_startup_progress_tests tests/retail_startup_progress_tests.cpp)
  target_link_libraries(retail_startup_progress_tests PRIVATE care_runtime)
  add_test(NAME retail_startup_progress_tests COMMAND retail_startup_progress_tests)

  add_executable(retail_startup_tables_tests tests/retail_startup_tables_tests.cpp)
  target_link_libraries(retail_startup_tables_tests PRIVATE care_runtime)
  add_test(NAME retail_startup_tables_tests COMMAND retail_startup_tables_tests)

  add_executable(retail_boot_probe_tests tests/retail_boot_probe_tests.cpp)
  target_link_libraries(retail_boot_probe_tests PRIVATE care_runtime)
  add_test(NAME retail_boot_probe_tests COMMAND retail_boot_probe_tests)

  add_executable(retail_effect_scheduler_tests tests/retail_effect_scheduler_tests.cpp)
  target_link_libraries(retail_effect_scheduler_tests PRIVATE care_runtime)
  add_test(NAME retail_effect_scheduler_tests COMMAND retail_effect_scheduler_tests)

  add_executable(retail_sample_playback_tests tests/retail_sample_playback_tests.cpp)
  target_link_libraries(retail_sample_playback_tests PRIVATE care_runtime)
  add_test(NAME retail_sample_playback_tests COMMAND retail_sample_playback_tests)

  add_executable(retail_audio_sequence_tests tests/retail_audio_sequence_tests.cpp)
  target_link_libraries(retail_audio_sequence_tests PRIVATE care_runtime)
  add_test(NAME retail_audio_sequence_tests COMMAND retail_audio_sequence_tests)

  add_executable(retail_voice_allocator_tests tests/retail_voice_allocator_tests.cpp)
  target_link_libraries(retail_voice_allocator_tests PRIVATE care_runtime)
  add_test(NAME retail_voice_allocator_tests COMMAND retail_voice_allocator_tests)

  add_executable(retail_physical_voice_tests tests/retail_physical_voice_tests.cpp)
  target_link_libraries(retail_physical_voice_tests PRIVATE care_runtime)
  add_test(NAME retail_physical_voice_tests COMMAND retail_physical_voice_tests)

  add_executable(retail_resource_decode_tests tests/retail_resource_decode_tests.cpp)
  target_link_libraries(retail_resource_decode_tests PRIVATE care_runtime)
  add_test(NAME retail_resource_decode_tests COMMAND retail_resource_decode_tests)

  add_executable(retail_extended_batch_tests tests/retail_extended_batch_tests.cpp)
  target_link_libraries(retail_extended_batch_tests PRIVATE care_runtime)
  add_test(NAME retail_extended_batch_tests COMMAND retail_extended_batch_tests)

  add_executable(retail_evidence_batch_tests tests/retail_evidence_batch_tests.cpp)
  target_link_libraries(retail_evidence_batch_tests PRIVATE care_runtime)
  add_test(NAME retail_evidence_batch_tests COMMAND retail_evidence_batch_tests)

  add_executable(retail_linked_primitives_tests tests/retail_linked_primitives_tests.cpp)
  target_link_libraries(retail_linked_primitives_tests PRIVATE care_runtime)
  add_test(NAME retail_linked_primitives_tests COMMAND retail_linked_primitives_tests)

  add_executable(runtime_model_tests tests/runtime_model_tests.cpp)
  target_link_libraries(runtime_model_tests PRIVATE care_runtime)
  add_test(NAME runtime_model_tests COMMAND runtime_model_tests)

  add_executable(retail_graphics_services_tests tests/retail_graphics_services_tests.cpp)
  target_link_libraries(retail_graphics_services_tests PRIVATE care_runtime)
  add_test(NAME retail_graphics_services_tests COMMAND retail_graphics_services_tests)

  add_executable(retail_word_operations_tests tests/retail_word_operations_tests.cpp)
  target_link_libraries(retail_word_operations_tests PRIVATE care_runtime)
  add_test(NAME retail_word_operations_tests COMMAND retail_word_operations_tests)

  add_executable(retail_hardware_leaf_batch_tests tests/retail_hardware_leaf_batch_tests.cpp)
  target_link_libraries(retail_hardware_leaf_batch_tests PRIVATE care_runtime)
  add_test(NAME retail_hardware_leaf_batch_tests COMMAND retail_hardware_leaf_batch_tests)

  add_executable(retail_object_services_tests tests/retail_object_services_tests.cpp)
  target_link_libraries(retail_object_services_tests PRIVATE care_runtime)
  add_test(NAME retail_object_services_tests COMMAND retail_object_services_tests)

  add_executable(retail_event_queue_tests tests/retail_event_queue_tests.cpp)
  target_link_libraries(retail_event_queue_tests PRIVATE care_runtime)
  add_test(NAME retail_event_queue_tests COMMAND retail_event_queue_tests)

  add_executable(retail_event_iteration_tests tests/retail_event_iteration_tests.cpp)
  target_link_libraries(retail_event_iteration_tests PRIVATE care_runtime)
  add_test(NAME retail_event_iteration_tests COMMAND retail_event_iteration_tests)


  add_executable(retail_object_registry_tests tests/retail_object_registry_tests.cpp)
  target_link_libraries(retail_object_registry_tests PRIVATE care_runtime)
  add_test(NAME retail_object_registry_tests COMMAND retail_object_registry_tests)

  add_executable(retail_object_heap_tests tests/retail_object_heap_tests.cpp)
  target_link_libraries(retail_object_heap_tests PRIVATE care_runtime)
  add_test(NAME retail_object_heap_tests COMMAND retail_object_heap_tests)

  add_executable(retail_direct_batch_tests tests/retail_direct_batch_tests.cpp)
  target_link_libraries(retail_direct_batch_tests PRIVATE care_runtime)
  add_test(NAME retail_direct_batch_tests COMMAND retail_direct_batch_tests)

  add_executable(retail_delegate_batch_tests tests/retail_delegate_batch_tests.cpp)
  target_link_libraries(retail_delegate_batch_tests PRIVATE care_runtime)
  add_test(NAME retail_delegate_batch_tests COMMAND retail_delegate_batch_tests)

  add_executable(retail_native_router_tests tests/retail_native_router_tests.cpp)
  target_link_libraries(retail_native_router_tests PRIVATE care_runtime)
  add_test(NAME retail_native_router_tests COMMAND retail_native_router_tests)

  add_executable(retail_gameplay_primitives_tests tests/retail_gameplay_primitives_tests.cpp)
  target_link_libraries(retail_gameplay_primitives_tests PRIVATE care_runtime)
  add_test(NAME retail_gameplay_primitives_tests COMMAND retail_gameplay_primitives_tests)

  add_executable(shape_sorter_handler_tests tests/shape_sorter_handler_tests.cpp)
  target_link_libraries(shape_sorter_handler_tests PRIVATE care_runtime)
  add_test(NAME shape_sorter_handler_tests COMMAND shape_sorter_handler_tests)
  if(CARE_RETAIL_ROM)
    add_executable(shape_sorter_scene_tests tests/shape_sorter_scene_tests.cpp)
    target_link_libraries(shape_sorter_scene_tests PRIVATE care_runtime)
    add_test(NAME shape_sorter_scene COMMAND shape_sorter_scene_tests "${CARE_RETAIL_ROM}")
    add_executable(shape_sorter_dispatch_tests tests/shape_sorter_dispatch_tests.cpp)
    target_include_directories(shape_sorter_dispatch_tests PRIVATE include)
    add_test(NAME shape_sorter_dispatch COMMAND shape_sorter_dispatch_tests "${CARE_RETAIL_ROM}")
    add_executable(shape_sorter_sprite_collision_tests tests/shape_sorter_sprite_collision_tests.cpp)
    target_include_directories(shape_sorter_sprite_collision_tests PRIVATE include)
    add_test(NAME shape_sorter_sprite_collision COMMAND shape_sorter_sprite_collision_tests "${CARE_RETAIL_ROM}")
    add_executable(shape_sorter_native_scene_tests tests/shape_sorter_native_scene_tests.cpp)
    target_include_directories(shape_sorter_native_scene_tests PRIVATE include)
    add_test(NAME shape_sorter_native_scene COMMAND shape_sorter_native_scene_tests "${CARE_RETAIL_ROM}")
    add_executable(shape_sorter_live_runtime_tests tests/shape_sorter_live_runtime_tests.cpp)
    target_link_libraries(shape_sorter_live_runtime_tests PRIVATE care_runtime)
    add_test(NAME shape_sorter_live_runtime COMMAND shape_sorter_live_runtime_tests "${CARE_RETAIL_ROM}")
    add_executable(native_host_session_tests tests/native_host_session_tests.cpp)
    target_link_libraries(native_host_session_tests PRIVATE care_runtime)
    add_test(NAME native_host_session COMMAND native_host_session_tests "${CARE_RETAIL_ROM}")
    add_executable(number_matching_runtime_tests tests/number_matching_runtime_tests.cpp)
    target_include_directories(number_matching_runtime_tests PRIVATE include)
    add_test(NAME number_matching_runtime COMMAND number_matching_runtime_tests "${CARE_RETAIL_ROM}")
    add_executable(number_matching_progress_tests tests/number_matching_progress_tests.cpp)
    target_include_directories(number_matching_progress_tests PRIVATE include)
    add_test(NAME number_matching_progress COMMAND number_matching_progress_tests "${CARE_RETAIL_ROM}")
    add_executable(number_matching_effects_tests tests/number_matching_effects_tests.cpp)
    target_include_directories(number_matching_effects_tests PRIVATE include)
    add_test(NAME number_matching_effects COMMAND number_matching_effects_tests "${CARE_RETAIL_ROM}")
    add_executable(number_matching_live_tests tests/number_matching_live_tests.cpp)
    target_link_libraries(number_matching_live_tests PRIVATE care_runtime)
    add_test(NAME number_matching_live COMMAND number_matching_live_tests "${CARE_RETAIL_ROM}")
    set_tests_properties(number_matching_live PROPERTIES TIMEOUT 120)
    add_executable(alphabet_adventure_runtime_tests tests/alphabet_adventure_runtime_tests.cpp)
    target_link_libraries(alphabet_adventure_runtime_tests PRIVATE care_runtime)
    add_test(NAME alphabet_adventure_runtime COMMAND alphabet_adventure_runtime_tests "${CARE_RETAIL_ROM}")
    add_executable(alphabet_adventure_live_tests tests/alphabet_adventure_live_tests.cpp)
    target_link_libraries(alphabet_adventure_live_tests PRIVATE care_runtime)
    add_test(NAME alphabet_adventure_live COMMAND alphabet_adventure_live_tests "${CARE_RETAIL_ROM}")
    set_tests_properties(alphabet_adventure_live PROPERTIES TIMEOUT 180)
    add_executable(color_champion_multiplayer_tests tests/color_champion_multiplayer_tests.cpp)
    target_link_libraries(color_champion_multiplayer_tests PRIVATE care_runtime)
    add_test(NAME color_champion_multiplayer COMMAND color_champion_multiplayer_tests "${CARE_RETAIL_ROM}")
    set_tests_properties(color_champion_multiplayer PROPERTIES TIMEOUT 180)
    add_executable(color_champion_modal_tests tests/color_champion_modal_tests.cpp)
    target_link_libraries(color_champion_modal_tests PRIVATE care_runtime)
    add_test(NAME color_champion_modal COMMAND color_champion_modal_tests "${CARE_RETAIL_ROM}")
    set_tests_properties(color_champion_modal PROPERTIES TIMEOUT 180)
    add_executable(friend_matching_runtime_tests tests/friend_matching_runtime_tests.cpp)
    target_include_directories(friend_matching_runtime_tests PRIVATE include)
    add_test(NAME friend_matching_runtime COMMAND friend_matching_runtime_tests "${CARE_RETAIL_ROM}")
    foreach(test alphabet_adventure_contact alphabet_adventure_lane)
        add_executable(${test}_tests tests/${test}_tests.cpp)
        target_link_libraries(${test}_tests PRIVATE care_runtime)
        add_test(NAME ${test} COMMAND ${test}_tests "${CARE_RETAIL_ROM}")
    endforeach()
  endif()

  add_executable(retail_mass_batch_tests tests/retail_mass_batch_tests.cpp)
  target_link_libraries(retail_mass_batch_tests PRIVATE care_runtime)
  add_test(NAME retail_mass_batch_tests COMMAND retail_mass_batch_tests)

  add_executable(retail_bulk_generated_tests tests/retail_bulk_generated_tests.cpp)
  target_link_libraries(retail_bulk_generated_tests PRIVATE care_runtime)
  add_test(NAME retail_bulk_generated_tests COMMAND retail_bulk_generated_tests)
endif()

if(BUILD_TESTING)
    add_executable(friend_matching_animation_tests tests/friend_matching_animation_tests.cpp)
    target_include_directories(friend_matching_animation_tests PRIVATE include)
    add_test(NAME friend_matching_animation_tests COMMAND friend_matching_animation_tests)
    add_executable(shape_sorter_gameplay_tests tests/shape_sorter_gameplay_tests.cpp)
    target_include_directories(shape_sorter_gameplay_tests PRIVATE include)
    add_test(NAME shape_sorter_gameplay_tests COMMAND shape_sorter_gameplay_tests)
    add_executable(shape_sorter_random_tests tests/shape_sorter_random_tests.cpp)
    target_include_directories(shape_sorter_random_tests PRIVATE include)
    add_test(NAME shape_sorter_random_tests COMMAND shape_sorter_random_tests)
    add_executable(shape_sorter_collision_tests tests/shape_sorter_collision_tests.cpp)
    target_include_directories(shape_sorter_collision_tests PRIVATE include)
    add_test(NAME shape_sorter_collision_tests COMMAND shape_sorter_collision_tests)
endif()

if(BUILD_TESTING)
  care_enable_test_assertions()
endif()

# Differential verification against the cartridge's own code: a µ'nSP
# interpreter runs the original function and the reconstruction on identical
# inputs. The interpreter's own self-test needs no cartridge; the differential
# test needs the assembled cartridge (CARE_RETAIL_ROM).
if(BUILD_TESTING)
  add_executable(unsp_selftest tests/differential/unsp.cpp tests/differential/unsp_selftest.cpp)
  target_compile_features(unsp_selftest PRIVATE cxx_std_26)
  target_link_libraries(unsp_selftest PRIVATE care_machine)
  add_test(NAME unsp_selftest COMMAND unsp_selftest)
endif()
# The cartridge's functions as structured C++, generated by tools/lift.
file(GLOB CARE_LIFTED_SOURCES CONFIGURE_DEPENDS src/lifted/*.cpp)
add_library(care_lifted STATIC ${CARE_LIFTED_SOURCES})
target_include_directories(care_lifted PUBLIC include)
target_compile_features(care_lifted PUBLIC cxx_std_26)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  # labels the structuring did not need, values kept for their names
  target_compile_options(care_lifted PRIVATE -Wno-unused-label -Wno-unused-but-set-variable)
endif()

# The whole game natively: the lifted functions, the few written by hand and
# the SPG24x hardware model.
add_library(care_machine STATIC src/machine/Spg24x.cpp src/machine/NativeMachine.cpp src/machine/HandWritten.cpp)
target_link_libraries(care_machine PUBLIC care_lifted)
target_compile_features(care_machine PUBLIC cxx_std_26)
add_executable(care_game src/app/care_game.cpp)
target_link_libraries(care_game PRIVATE care_machine)

# The enhanced game: the same with the changes of records/patches.tsv.
add_library(care_enhanced STATIC enhanced/src/machine/Patches.cpp)
target_include_directories(care_enhanced PUBLIC enhanced/include)
target_link_libraries(care_enhanced PUBLIC care_machine)
if(BUILD_TESTING)
  add_executable(enhanced_patches_tests tests/enhanced/patches_tests.cpp)
  target_link_libraries(enhanced_patches_tests PRIVATE care_enhanced)
  add_test(NAME enhanced_patches COMMAND enhanced_patches_tests)
endif()

if(WIN32 AND CARE_WINDOWS_MENU_WINDOW)
  add_executable(care_game_windows WIN32 src/app/care_game_windows.cpp)
  add_executable(care_bears_windows WIN32 enhanced/src/app/care_bears_windows.cpp)
  target_link_libraries(care_bears_windows PRIVATE care_enhanced)
  foreach(app IN ITEMS care_game_windows care_bears_windows)
    target_compile_definitions(${app} PRIVATE UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00)
    target_link_libraries(${app} PRIVATE care_machine user32 gdi32 ole32 uuid comdlg32 shell32)
    if(MINGW)
      target_link_options(${app} PRIVATE -municode -static -static-libgcc -static-libstdc++)
    elseif(MSVC)
      set_property(TARGET ${app} care_machine care_enhanced care_lifted PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    if(BUILD_TESTING AND CARE_RETAIL_ROM)
      add_test(NAME ${app} COMMAND ${app} --self-test "${CARE_RETAIL_ROM}" "${CMAKE_CURRENT_BINARY_DIR}/${app}.txt")
    endif()
  endforeach()
endif()

if(BUILD_TESTING AND CARE_RETAIL_ROM)
  # setitimer/siglongjmp: POSIX only
  if(UNIX)
    add_executable(lifted_functions_diff tests/differential/unsp.cpp tests/differential/lifted_functions_diff.cpp)
    target_link_libraries(lifted_functions_diff PRIVATE care_machine care_runtime)
    set(CARE_LIFTED_REPORTS "")
    foreach(part RANGE 0 3)
      add_test(NAME differential_lifted_functions_${part}
        COMMAND lifted_functions_diff "${CARE_RETAIL_ROM}"
          "${CMAKE_CURRENT_BINARY_DIR}/differential-lifted-functions-${part}.tsv"
          "${CMAKE_CURRENT_SOURCE_DIR}/records/functions.tsv"
          "${CMAKE_CURRENT_SOURCE_DIR}/records/unset_locals.tsv")
      set_tests_properties(differential_lifted_functions_${part} PROPERTIES
        ENVIRONMENT "CARE_DIFF_SHARD=${part}/4" FIXTURES_SETUP differential_reports)
      list(APPEND CARE_LIFTED_REPORTS "${CMAKE_CURRENT_BINARY_DIR}/differential-lifted-functions-${part}.tsv")
    endforeach()
  endif()
  # The original and the native machine side by side from reset. The seeds are
  # the random players that reached the most functions (docs/VERIFICATION.md).
  if(UNIX)
    add_executable(machine_diff tests/differential/unsp.cpp tests/differential/machine_diff.cpp)
    target_link_libraries(machine_diff PRIVATE care_machine)
    foreach(seed IN ITEMS 18 22 28 43 46 50)
      add_test(NAME differential_machine_${seed}
        COMMAND machine_diff "${CARE_RETAIL_ROM}" 9000 random:${seed} "${CMAKE_CURRENT_BINARY_DIR}/differential-machine-${seed}.tsv"
          "${CMAKE_CURRENT_SOURCE_DIR}/records/unset_locals.tsv")
      set_tests_properties(differential_machine_${seed} PROPERTIES FIXTURES_SETUP differential_reports)
      list(APPEND CARE_MACHINE_REPORTS "${CMAKE_CURRENT_BINARY_DIR}/differential-machine-${seed}.tsv")
    endforeach()
    # The same for the Rust of tools/lift (enhanced-rust/, without its changes).
    find_program(CARE_CARGO cargo)
    option(CARE_RUST_TESTS "Also compare the Rust version with the original" ON)
    if(CARE_CARGO AND CARE_RUST_TESTS)
      set(CARE_BRIDGE "${CMAKE_CURRENT_BINARY_DIR}/rust/release/libcare_bridge.a")
      add_custom_target(care_bridge BYPRODUCTS "${CARE_BRIDGE}"
        COMMAND "${CARE_CARGO}" build --release --locked -p care-bridge --target-dir "${CMAKE_CURRENT_BINARY_DIR}/rust"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/enhanced-rust")
      add_executable(rust_machine_diff tests/differential/unsp.cpp tests/differential/machine_diff.cpp src/machine/Spg24x.cpp)
      add_dependencies(rust_machine_diff care_bridge)
      target_compile_definitions(rust_machine_diff PRIVATE CARE_RUST)
      target_include_directories(rust_machine_diff PRIVATE include)
      target_link_libraries(rust_machine_diff PRIVATE "${CARE_BRIDGE}" pthread ${CMAKE_DL_LIBS} m)
      foreach(seed IN ITEMS 18 46)
        add_test(NAME differential_rust_machine_${seed}
          COMMAND rust_machine_diff "${CARE_RETAIL_ROM}" 9000 random:${seed} "${CMAKE_CURRENT_BINARY_DIR}/differential-rust-machine-${seed}.tsv"
            "${CMAKE_CURRENT_SOURCE_DIR}/records/unset_locals.tsv")
      endforeach()
    endif()
    add_test(NAME care_game_draws COMMAND care_game "${CARE_RETAIL_ROM}" --frames 9000 --script random:4 --draw-every 10
      --out "${CMAKE_CURRENT_BINARY_DIR}/care-game")
  endif()
  foreach(batch IN ITEMS direct delegate)
    add_executable(${batch}_functions_diff
      tests/differential/unsp.cpp
      tests/differential/${batch}_functions_diff.cpp)
    target_link_libraries(${batch}_functions_diff PRIVATE care_machine care_runtime)
    add_test(NAME differential_${batch}_functions
      COMMAND ${batch}_functions_diff "${CARE_RETAIL_ROM}"
        "${CMAKE_CURRENT_SOURCE_DIR}/analysis/ghidra_main_rom/signatures.tsv"
        "${CMAKE_CURRENT_BINARY_DIR}/differential-${batch}-functions.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/records/functions.tsv"
        "${CMAKE_CURRENT_SOURCE_DIR}/records/signatures.tsv")
    set_tests_properties(differential_${batch}_functions PROPERTIES FIXTURES_SETUP differential_reports)
  endforeach()
  # Every function the records claim as `matches` must have been proven above.
  add_test(NAME records_matches_proven
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/records.py" proven
      "${CMAKE_CURRENT_BINARY_DIR}/differential-direct-functions.tsv"
      "${CMAKE_CURRENT_BINARY_DIR}/differential-delegate-functions.tsv"
      ${CARE_LIFTED_REPORTS} ${CARE_MACHINE_REPORTS})
  set_tests_properties(records_matches_proven PROPERTIES FIXTURES_REQUIRED differential_reports)
endif()
