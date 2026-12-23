foreach(example lua_consumer bridge_consumer tool_registry)
  add_executable(${example} ${PROJECT_SOURCE_DIR}/examples/${example}.cpp)
  target_link_libraries(${example} PRIVATE kernel)
endforeach()
