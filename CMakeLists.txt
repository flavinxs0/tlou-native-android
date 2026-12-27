cmake_minimum_required(VERSION 3.16)
project(tlou_native_streaming LANGUAGES CXX)

add_library(tlou_streaming STATIC
    src/streaming_file.cpp
)
target_include_directories(tlou_streaming PUBLIC include)
target_compile_features(tlou_streaming PUBLIC cxx_std_17)
target_compile_options(tlou_streaming PRIVATE -Wall -Wextra -Wpedantic)

add_executable(streaming_file_test
    tests/streaming_file_test.cpp
)
target_link_libraries(streaming_file_test PRIVATE tlou_streaming)
target_compile_features(streaming_file_test PRIVATE cxx_std_17)
target_compile_options(streaming_file_test PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_test(NAME streaming_file_test COMMAND streaming_file_test)
