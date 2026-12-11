cmake_minimum_required(VERSION 3.16)
project(AbsensiFaceIDWeb VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic -pthread)
endif()

find_package(Threads REQUIRED)

# Optional OpenCV support (enabled automatically if installed)
option(USE_OPENCV "Enable OpenCV DNN face detection & embedding" ON)
if(USE_OPENCV)
    find_package(OpenCV QUIET)
    if(OpenCV_FOUND)
        message(STATUS "OpenCV found: ${OpenCV_VERSION}")
        add_compile_definitions(HAS_OPENCV=1)
    else()
        message(WARNING "USE_OPENCV=ON but OpenCV not found. Compiling in simulation/fallback embedding mode.")
    endif()
endif()

# Optional SQLite3 support (enabled automatically if installed)
option(USE_SQLITE3 "Enable SQLite3 persistent database" OFF)
if(USE_SQLITE3)
    find_path(SQLITE3_INCLUDE_DIR sqlite3.h)
    find_library(SQLITE3_LIBRARY sqlite3)
    if(SQLITE3_INCLUDE_DIR AND SQLITE3_LIBRARY)
        message(STATUS "SQLite3 found: ${SQLITE3_LIBRARY}")
        add_compile_definitions(HAS_SQLITE3=1)
    else()
        message(WARNING "USE_SQLITE3=ON but SQLite3 not found. Using file-backed JSON/CSV persistence.")
    endif()
endif()

set(SOURCES
    src/main.cpp
    src/Config.cpp
    src/Logger.cpp
    src/Database.cpp
    src/FaceEngine.cpp
    src/AttendanceService.cpp
    src/HttpServer.cpp
)

add_executable(absensi_face_id ${SOURCES})
target_include_directories(absensi_face_id PRIVATE include)
target_link_libraries(absensi_face_id PRIVATE Threads::Threads)

if(USE_OPENCV AND OpenCV_FOUND)
    target_include_directories(absensi_face_id PRIVATE ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(absensi_face_id PRIVATE ${OpenCV_LIBS})
endif()

if(USE_SQLITE3 AND SQLITE3_INCLUDE_DIR AND SQLITE3_LIBRARY)
    target_include_directories(absensi_face_id PRIVATE ${SQLITE3_INCLUDE_DIR})
    target_link_libraries(absensi_face_id PRIVATE ${SQLITE3_LIBRARY})
endif()

if(WIN32)
    target_link_libraries(absensi_face_id PRIVATE ws2_32)
endif()
