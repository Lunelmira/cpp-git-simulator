#ifndef GIT_SIMULATOR_COMMAND_LINE_APP_HPP
#define GIT_SIMULATOR_COMMAND_LINE_APP_HPP

#include "Repository.hpp"
#include "VirtualFileSystem.hpp"

#include <string>
#include <vector>

class CommandLineApp {
private:
    VirtualFileSystem vfs;
    Repository* repo;
    std::string configUserName;
    std::string configUserEmail;

    std::vector<std::string> tokenize(const std::string& rawLine) const;
    Repository& requireRepo();
    void handleShellCommand(const std::string& rawLine, const std::vector<std::string>& tokens);
    void handleGitCommand(const std::vector<std::string>& tokens);

public:
    CommandLineApp();
    CommandLineApp(const CommandLineApp& other);
    CommandLineApp& operator=(CommandLineApp other);
    ~CommandLineApp();

    void swap(CommandLineApp& other) noexcept;
    void run();
};

#endif