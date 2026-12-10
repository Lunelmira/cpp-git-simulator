cmake_minimum_required(VERSION 3.14)
project(CppGitSimulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

add_executable(git_sim
    source/GitException.cpp
    source/FSNode.cpp
    source/VirtualFileSystem.cpp
    source/Commit.cpp
    source/Branch.cpp
    source/StagingArea.cpp
    source/Repository.cpp
    source/CommandLineApp.cpp
    source/main.cpp
)

target_compile_options(git_sim PRIVATE -Wall -Wextra -pedantic)