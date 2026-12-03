cmake_minimum_required(VERSION 3.16)
project(QuoteMonitor LANGUAGES C CXX)    #c for sqlite

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite/sqlite3.c)
    add_library(sqlite3 STATIC third_party/sqlite/sqlite3.c)
    target_include_directories(sqlite3 PUBLIC third_party/sqlite)
    if(NOT WIN32)
        find_package(Threads REQUIRED)
        target_link_libraries(sqlite3 PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
    endif()
    set(QM_SQLITE_TARGET sqlite3)
else()
    find_package(SQLite3 REQUIRED)
    set(QM_SQLITE_TARGET SQLite::SQLite3)
endif()

#sanechkas layer
add_library(qm_core STATIC
    src/db/Database.cpp
    src/db/Statement.cpp
    src/repo/UserRepository.cpp
    src/repo/QuoteRepository.cpp
)
target_include_directories(qm_core PUBLIC src)
target_link_libraries(qm_core PUBLIC ${QM_SQLITE_TARGET})

#demo / entry point
add_executable(quote_monitor src/main.cpp)
target_link_libraries(quote_monitor PRIVATE qm_core)

# Put a CMakeLists.txt into src/api or src/ui and it is picked up automatically
# Inside it: add_library(qm_api ...) / add_library(qm_ui ...) and
# target_link_libraries(qm_api PUBLIC qm_core)
foreach(module api ui)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/${module}/CMakeLists.txt)
        add_subdirectory(src/${module})
    endif()
endforeach()

enable_testing()
add_executable(db_tests tests/db_tests.cpp)
target_link_libraries(db_tests PRIVATE qm_core)
add_test(NAME db_tests COMMAND db_tests)
