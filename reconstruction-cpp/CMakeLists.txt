cmake_minimum_required(VERSION 3.30)
project(care_bears_reconstruction LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(care_runtime STATIC
  src/graphics/RetailGraphicsServices.cpp
  src/activities/ShapeSorterRuntime.cpp
  src/runtime/RetailObjectHeap.cpp
  src/runtime/RetailObjectServices.cpp
  src/runtime/RetailObjectRegistry.cpp
  src/runtime/RetailEventIteration.cpp
  src/runtime/RetailEventQueue.cpp
  src/runtime/RetailActivityHandlers.cpp
  src/runtime/RetailHardwareLeafBatch.cpp
  src/platform/RetailWordOperations.cpp
  src/runtime/RetailDirectBatch.cpp
  src/runtime/RetailDelegateBatch.cpp
  src/runtime/RetailNativeRouter.cpp
  src/runtime/RetailGameplayPrimitives.cpp
)
target_include_directories(care_runtime PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(care_runtime PUBLIC cxx_std_26)

include(CTest)
if(BUILD_TESTING)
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

  add_executable(retail_activity_handlers_tests tests/retail_activity_handlers_tests.cpp)
  target_link_libraries(retail_activity_handlers_tests PRIVATE care_runtime)
  add_test(NAME retail_activity_handlers_tests COMMAND retail_activity_handlers_tests)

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
endif()
