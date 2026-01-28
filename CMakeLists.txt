cmake_minimum_required(VERSION 3.10)
project(OSRGameServer VERSION 1.0)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(PostgreSQL REQUIRED)
find_package(OpenSSL REQUIRED)

# Find libpqxx (C++ PostgreSQL library)
find_library(PQXX_LIB pqxx REQUIRED)
find_path(PQXX_INCLUDE_DIR pqxx/pqxx REQUIRED)

# Include directories
include_directories(
    ${PostgreSQL_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIR}
    ${PQXX_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Source files
set(SOURCES
    src/core/server.cpp
    # Add more source files here as you create them
)

set(HEADERS
    src/core/server.h
    src/database/database.h
    src/auth/user_auth.h
    # Add more header files here
)
# Create executable
add_executable(osr_server ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(osr_server
    ${PostgreSQL_LIBRARIES}
    ${OPENSSL_LIBRARIES}
    ${PQXX_LIB}
    pthread
)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(osr_server PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
endif()

# Install targets
install(TARGETS osr_server DESTINATION bin)
install(FILES db_config.ini.example DESTINATION etc)

# Print configuration
message(STATUS "=================================")
message(STATUS "OSR Game Server Configuration")
message(STATUS "=================================")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "PostgreSQL includes: ${PostgreSQL_INCLUDE_DIRS}")
message(STATUS "PostgreSQL libraries: ${PostgreSQL_LIBRARIES}")
message(STATUS "OpenSSL includes: ${OPENSSL_INCLUDE_DIR}")
message(STATUS "OpenSSL libraries: ${OPENSSL_LIBRARIES}")
message(STATUS "libpqxx: ${PQXX_LIB}")
message(STATUS "=================================")
