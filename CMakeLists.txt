cmake_minimum_required(VERSION 3.15)
project(SecureFileStorage VERSION 1.0 LANGUAGES CXX)

# Set C++ Standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags for security and optimization
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -Wpedantic")
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0 -fsanitize=address")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

# Find required packages
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

# Check for SQLite3
find_library(SQLITE3_LIBRARY sqlite3)
if(NOT SQLITE3_LIBRARY)
    message(FATAL_ERROR "SQLite3 library not found. Install with: sudo apt-get install libsqlite3-dev")
endif()

# Include directories
include_directories(
    ${PROJECT_SOURCE_DIR}/include
    ${OPENSSL_INCLUDE_DIR}
)

# Source files
set(COMMON_SOURCES
    src/CryptoManager.cpp
    src/DatabaseManager.cpp
    src/Protocol.cpp
)

# Server executable
add_executable(server
    src/Server.cpp
    ${COMMON_SOURCES}
)

target_link_libraries(server
    ${OPENSSL_LIBRARIES}
    ${SQLITE3_LIBRARY}
    Threads::Threads
)

# Client executable
add_executable(client
    src/Client.cpp
    src/Protocol.cpp
    src/CryptoManager.cpp
)

target_link_libraries(client
    ${OPENSSL_LIBRARIES}
    Threads::Threads
)

# Installation rules
install(TARGETS server client
    RUNTIME DESTINATION bin
)

# Create necessary directories
file(MAKE_DIRECTORY ${PROJECT_SOURCE_DIR}/db)
file(MAKE_DIRECTORY ${PROJECT_SOURCE_DIR}/data/encrypted_files)

# Print build information
message(STATUS "")
message(STATUS "=== Secure File Storage System ===")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ Standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "OpenSSL version: ${OPENSSL_VERSION}")
message(STATUS "SQLite3 library: ${SQLITE3_LIBRARY}")
message(STATUS "")
