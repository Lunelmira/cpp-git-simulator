# C++ Git Simulator

A command-line Git version control simulator built from scratch in **C++17** using Object-Oriented Programming principles and an in-memory virtual file system.

## Key Features & Design Constraints
- **Pure Standard OOP Architecture:** Implemented cleanly with classes (`FSNode`, `VirtualFileSystem`, `Commit`, `Branch`, `StagingArea`, `Repository`, `CommandLineApp`, `GitException`) and strict **Rule of Three** manual memory management.
- **Architectural Constraints:** Built without `<memory>`, `<map>`, `<unordered_map>`, `<filesystem>`, or `struct` keywords.
- **3-Way Merge & Conflict Resolution:** Supports common ancestor discovery, automatic non-overlapping line merging, conflict marker generation (`<<<<<<<`, `=======`, `>>>>>>>`), and merge-state locking until conflicts are resolved and committed.

## Project Structure
```text
cpp-git-simulator/
├── include/          # Header files (.hpp)
├── source/           # Implementation files (.cpp)
├── Makefile          # Make build configuration
├── CMakeLists.txt    # CMake build configuration
└── README.md         # Project documentation