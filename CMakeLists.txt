cmake_minimum_required(VERSION 3.16)
project(QuoteMonitor LANGUAGES C CXX) # C is needed to compile sqlite3.c

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
        cpr
        GIT_REPOSITORY https://github.com/libcpr/cpr.git
        GIT_TAG 1.10.5
)
FetchContent_MakeAvailable(cpr)

FetchContent_Declare(
        json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
)
FetchContent_MakeAvailable(json)

add_library(sqlite3 STATIC third_party/sql/sqlite3.c)
target_include_directories(sqlite3 PUBLIC third_party/sql)

add_executable(monitor
        src/main.cpp
        src/network_worker.cpp
        include/thread_safe_queue.h
        include/network_worker.h
)

target_include_directories(monitor PRIVATE include)

target_link_libraries(monitor PRIVATE
        sqlite3
        cpr::cpr
        nlohmann_json::nlohmann_json
)

target_precompile_headers(monitor PRIVATE
        <string> <vector> <iostream> <sqlite3.h>
)