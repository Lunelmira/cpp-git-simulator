#ifndef GIT_SIMULATOR_STAGING_AREA_HPP
#define GIT_SIMULATOR_STAGING_AREA_HPP

#include "VirtualFileSystem.hpp"

#include <string>
#include <vector>

class StagedItem {
private:
    std::string filePath;
    bool deletedFlag;
    std::vector<std::string> lines;

public:
    StagedItem(const std::string& path, bool isDeleted, const std::vector<std::string>& fileLines);

    const std::string& getPath() const;
    bool isDeleted() const;
    void setDeleted(bool flag);
    const std::vector<std::string>& getLines() const;
    void setLines(const std::vector<std::string>& fileLines);
};

class StagingArea {
private:
    std::vector<StagedItem> items;

    int findItemIndex(const std::string& path) const;

public:
    void resetFromSnapshot(const std::vector<FileEntry>& snapshot);
    void stageFilePresent(const std::string& path, const std::vector<std::string>& lines);
    void stageFileDeleted(const std::string& path);
    void unstageFile(const std::string& path, const std::vector<FileEntry>& baseSnapshot);

    bool hasEntry(const std::string& path) const;
    bool isMarkedDeleted(const std::string& path) const;
    const std::vector<std::string>& getStagedLines(const std::string& path) const;
    std::vector<FileEntry> buildSnapshot() const;
};

#endif