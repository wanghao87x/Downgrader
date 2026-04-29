cmake_minimum_required(VERSION 3.16)
project(downgrader_demo LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(downgrader
  src/downgrader.cpp
  src/rpc_agent.cpp
)
target_include_directories(downgrader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_executable(downgrader_basic examples/downgrader_basic.cpp)
target_link_libraries(downgrader_basic PRIVATE downgrader)

add_executable(downgrader_break examples/downgrader_break.cpp)
target_link_libraries(downgrader_break PRIVATE downgrader)

add_executable(downgrader_recovery examples/downgrader_recovery.cpp)
target_link_libraries(downgrader_recovery PRIVATE downgrader)

add_executable(rpc_agent_fallback examples/rpc_agent_fallback.cpp)
target_link_libraries(rpc_agent_fallback PRIVATE downgrader)
