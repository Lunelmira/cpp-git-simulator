#ifndef GIT_SIMULATOR_COMMIT_HPP
#define GIT_SIMULATOR_COMMIT_HPP

#include "VirtualFileSystem.hpp"

#include <string>
#include <vector>

class Commit {
private:
    int commitId;
    std::vector<int> parentIds;
    std::string message;
    std::string authorName;
    std::string authorEmail;
    std::string timestamp;
    std::vector<FileEntry> fileSnapshot;

public:
    Commit(
        int id,
        const std::vector<int>& parents,
        const std::string& msg,
        const std::string& author,
        const std::string& email,
        const std::string& timeStr,
        const std::vector<FileEntry>& snapshot);

    int getId() const;
    const std::vector<int>& getParentIds() const;
    const std::string& getMessage() const;
    const std::string& getAuthorName() const;
    const std::string& getAuthorEmail() const;
    const std::string& getTimestamp() const;
    const std::vector<FileEntry>& getSnapshot() const;
};

#endif