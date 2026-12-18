set(CMAKE_AUTOMOC ON)

find_package(Qt6 QUIET COMPONENTS Widgets)

if(Qt6_FOUND)
    add_library(qm_ui STATIC
            app_backend.cpp
            main_window.cpp
            ${CMAKE_SOURCE_DIR}/include/app_backend.hpp
            ${CMAKE_SOURCE_DIR}/include/main_window.hpp
            ${CMAKE_SOURCE_DIR}/include/ui_services.hpp
    )

    target_include_directories(qm_ui PUBLIC
            ${CMAKE_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/src
    )

    target_link_libraries(qm_ui PUBLIC
            qm_core
            qm_net
            Qt6::Widgets
            cpr::cpr
            nlohmann_json::nlohmann_json
    )

    add_executable(quote_monitor_ui
            ui_main.cpp
    )

    target_link_libraries(quote_monitor_ui PRIVATE
            qm_ui
    )
endif()
