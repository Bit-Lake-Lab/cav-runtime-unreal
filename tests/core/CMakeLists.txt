# Builds the plugin's engine-free core with the flags Unreal compiles modules with (no
# exceptions, no RTTI) and tests it.
#
#   cmake -S tests/core -B tests/build && cmake --build tests/build && ctest --test-dir tests/build
#
# With -DCAV_LIBRARY=<the runtime library> the real runtime is tested too: it downloads a model
# of 90 MB into CAV_DATA. -DCAV_BUNDLE=<folder from scripts/bundle-model.py> adds the bundled
# models; several folders go in one list, separated by semicolons.
cmake_minimum_required(VERSION 3.16)
project(cav_unreal_core CXX)

set(CMAKE_CXX_STANDARD 17 CACHE STRING "")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CAV_LIBRARY "" CACHE FILEPATH "The CAV Runtime library to test with")
set(CAV_DATA "${CMAKE_BINARY_DIR}/data" CACHE PATH "Where the runtime keeps its models")
set(CAV_BUNDLE "" CACHE STRING "Folders of bundled models")
set(CAV_SANITIZE "" CACHE STRING "For instance address,undefined or thread")

find_package(Threads REQUIRED)
set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../../Source/CavRuntime/Private/Core)
file(GLOB CORE_SOURCES ${CORE}/*.cpp)
add_library(cavcore STATIC ${CORE_SOURCES})
target_include_directories(cavcore PUBLIC ${CORE})
target_link_libraries(cavcore PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
if(MSVC)
  target_compile_options(cavcore PUBLIC /utf-8)
  target_compile_options(cavcore PRIVATE /W4 /WX /GR- /D_HAS_EXCEPTIONS=0)
else()
  target_compile_options(cavcore PRIVATE -Wall -Wextra -Wshadow -Wundef -Werror -fno-exceptions -fno-rtti)
endif()
if(CAV_SANITIZE)
  target_compile_options(cavcore PUBLIC -fsanitize=${CAV_SANITIZE} -fno-omit-frame-pointer)
  target_link_options(cavcore PUBLIC -fsanitize=${CAV_SANITIZE})
endif()

enable_testing()
add_library(fake_runtime MODULE fake_runtime.cpp)
add_library(fake_runtime_decides MODULE fake_runtime.cpp)
target_compile_definitions(fake_runtime_decides PRIVATE FAKE_DECIDES)
target_link_libraries(fake_runtime PRIVATE Threads::Threads)
target_link_libraries(fake_runtime_decides PRIVATE Threads::Threads)

foreach(name core lifecycle runtime)
  add_executable(test_${name} test_${name}.cpp)
  target_link_libraries(test_${name} PRIVATE cavcore)
endforeach()
add_test(NAME core COMMAND test_core)
add_test(NAME lifecycle COMMAND test_lifecycle $<TARGET_FILE:fake_runtime> 0)
add_test(NAME lifecycle_decides COMMAND test_lifecycle $<TARGET_FILE:fake_runtime_decides> 1)
if(CAV_LIBRARY)
  add_test(NAME runtime COMMAND test_runtime ${CAV_LIBRARY} ${CAV_DATA} ${CAV_BUNDLE})
endif()
