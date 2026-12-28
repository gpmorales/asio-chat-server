cmake_minimum_required(VERSION 3.28)
project(asio_server LANGUAGES CXX)

# ── Language standard ──────────────────────────
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)          # -std=c++23, not -std=gnu++23

# Writes build/compile_commands.json so editors (clangd) see the same flags.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ── Dependencies ───────────────────────────────
# Homebrew Boost. Asio and UUID are header-only, so Boost::headers is enough.
find_package(Boost 1.92 CONFIG REQUIRED)

# ── Server executable ──────────────────────────
add_executable(chat_server
    src/main.cpp
        src/room.cpp
    src/util/byte_buffer.cpp
    src/util/uuid.cpp
        include/chat/message/message_header.hpp
)

target_include_directories(chat_server PRIVATE include)
target_link_libraries(chat_server PRIVATE Boost::headers)
target_compile_options(chat_server PRIVATE -Wall -Wextra -Wpedantic)
