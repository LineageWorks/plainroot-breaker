cmake_minimum_required(VERSION 3.21)
project(plainroot_breaker_godot LANGUAGES CXX)

set(PLAINROOT_GODOT_DIR "" CACHE PATH "Plainroot shared Godot extension")
add_subdirectory("${PLAINROOT_GODOT_DIR}" plainroot-godot)

include(catalog.cmake)
add_library(plainroot_breaker_godot SHARED breaker_extension.cpp ../../src/breaker.cpp)
target_include_directories(plainroot_breaker_godot PRIVATE ../../src "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(plainroot_breaker_godot PRIVATE cxx_std_23)
target_link_libraries(plainroot_breaker_godot PRIVATE godot::cpp)
set_target_properties(plainroot_breaker_godot PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
install(TARGETS plainroot_breaker_godot LIBRARY DESTINATION bin)

enable_testing()
add_executable(breaker-rules-test ../../tests/rules.cpp ../../src/breaker.cpp)
target_include_directories(breaker-rules-test PRIVATE ../../src "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(breaker-rules-test PRIVATE cxx_std_23)
add_test(NAME breaker-rules COMMAND breaker-rules-test)
