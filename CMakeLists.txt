cmake_minimum_required(VERSION 3.20)
project(shellayloi CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -g -fsanitize=address,undefined)
add_link_options(-fsanitize=address,undefined)

add_library(shellayloi_core src/builtins.cpp src/executor.cpp src/expand.cpp src/lexer.cpp
            src/parser.cpp src/jobs.cpp src/glob.cpp)
target_include_directories(shellayloi_core PUBLIC src)

add_executable(shellayloi src/main.cpp)
target_link_libraries(shellayloi shellayloi_core ${CMAKE_DL_LIBS})

add_executable(shellayloi_tests tests/unit_main.cpp)
target_link_libraries(shellayloi_tests shellayloi_core)

# --- plugins ---
add_library(hello MODULE plugins/hello.cpp)
set_target_properties(hello PROPERTIES PREFIX "")
target_include_directories(hello PRIVATE src)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(OpenSSL REQUIRED)
add_library(spotify MODULE plugins/spotify/spotify.cpp plugins/spotify/http.cpp plugins/spotify/auth.cpp)
set_target_properties(spotify PROPERTIES PREFIX "")
target_include_directories(spotify PRIVATE src)
target_link_libraries(spotify PRIVATE CURL::libcurl nlohmann_json::nlohmann_json OpenSSL::Crypto)

# --- tests ---
enable_testing()
add_test(NAME vanilla COMMAND shellayloi_tests)
add_test(NAME plugin
         COMMAND sh -c "printf 'load ./hello.so\\nhello world\\n' | ./shellayloi"
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(plugin PROPERTIES PASS_REGULAR_EXPRESSION "hello from a plugin, world")