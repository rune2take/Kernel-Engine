add_library(kernel
  core/kernel.cpp
  core/hook_registry.cpp
  backend/null_backend.cpp
  scheduler/scheduler.cpp
  ports/port_registry.cpp
  observe/diagnostics.cpp
  lifecycle/lifecycle.cpp)
target_include_directories(kernel PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(kernel PUBLIC cxx_std_17)
target_link_libraries(kernel PUBLIC Threads::Threads)
if(WIN32)
  target_compile_definitions(kernel PRIVATE KERNEL_PLATFORM_WINDOWS=1)
else()
  target_compile_definitions(kernel PRIVATE KERNEL_PLATFORM_STUB=1)
endif()
