cmake_minimum_required(VERSION 3.16)
project(thermokernel VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Prefer g++ on Linux because clang++ in this container is not wired to libstdc++.
if(NOT WIN32 AND NOT CMAKE_CXX_COMPILER)
    find_program(GXX g++)
    if(GXX)
        set(CMAKE_CXX_COMPILER "${GXX}")
    endif()
endif()

if(NOT WIN32)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
endif()

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

set(SOURCES
    src/thermokernel.cpp
    src/config.cpp
    src/nvml_client.cpp
    src/thermal_controller.cpp
    src/http_server.cpp
    src/metrics.cpp
    src/workload_hooks.cpp
)

add_executable(thermokernel ${SOURCES})

if(NOT WIN32)
    target_link_libraries(thermokernel ${CMAKE_DL_LIBS} pthread)
endif()

install(TARGETS thermokernel DESTINATION bin)
install(FILES config/thermokernel.conf DESTINATION etc/thermokernel)
install(FILES systemd/thermokernel.service DESTINATION lib/systemd/system)
