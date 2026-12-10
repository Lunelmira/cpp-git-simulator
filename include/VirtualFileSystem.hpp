#ifndef GIT_SIMULATOR_VIRTUAL_FILE_SYSTEM_HPP
#define GIT_SIMULATOR_VIRTUAL_FILE_SYSTEM_HPP

#include "FSNode.hpp"

#include <string>
#include <vector>

class FileEntry {
private:
    std::string filePath;
    std::vector<std::string> lines;

public:
    FileEntry();
    FileEntry(const std::string& path, const std::vector<std::string>& fileLines);

    const std::string& getPath() const;
    void setPath(const std::string& path);
    const std::vector<std::string>& getLines() const;
    void setLines(const std::vector<std::string>& fileLines);

    bool operator==(const FileEntry& other) const;
    bool operator!=(const FileEntry& other) const;
};

class VirtualFileSystem {
private:
    DirectoryNode* rootDir;
    DirectoryNode* currentDir;

    std::vector<std::string> splitPath(const std::string& path) const;
    std::string nodeToAbsolutePath(const FSNode* node) const;
    DirectoryNode* resolveDirectoryFromRoot(DirectoryNode* root, const std::string& absPath) const;
    void collectFilesRecursive(
        const DirectoryNode* dir,
        const std::string& currentRelPath,
        std::vector<FileEntry>& outFiles) const;

public:
    VirtualFileSystem();
    VirtualFileSystem(const VirtualFileSystem& other);
    VirtualFileSystem& operator=(VirtualFileSystem other);
    ~VirtualFileSystem();

    void swap(VirtualFileSystem& other) noexcept;

    static bool isAllowedAsciiChar(char ch);
    static void validateName(const std::string& name);
    static void validateRepoRelativePath(const std::string& relPath);
    static std::string normalizeRepoPath(const std::string& path);

    static int findEntryIndex(const std::vector<FileEntry>& entries, const std::string& path);
    static bool hasEntry(const std::vector<FileEntry>& entries, const std::string& path);
    static std::vector<std::string> getEntryLines(
        const std::vector<FileEntry>& entries,
        const std::string& path);
    static void setEntryLines(
        std::vector<FileEntry>& entries,
        const std::string& path,
        const std::vector<std::string>& lines);
    static void removeEntry(std::vector<FileEntry>& entries, const std::string& path);
    static bool areSnapshotsEqual(
        const std::vector<FileEntry>& a,
        const std::vector<FileEntry>& b);

    std::string pwd() const;
    void mkdir(const std::string& dirName);
    void cd(const std::string& address);
    std::vector<std::string> ls() const;
    void touch(const std::string& fileName);
    void writeFileOverwrite(const std::string& fileName, const std::string& text);
    void writeFileAppend(const std::string& fileName, const std::string& text);
    std::string cat(const std::string& fileName) const;
    void rm(const std::string& fileName);

    bool isInsideRepo(const std::string& repoRootAbs) const;
    std::string getCurrentRepoRelativeDir(const std::string& repoRootAbs) const;
    std::string toRepoRelativePath(const std::string& repoRootAbs, const std::string& localName) const;

    bool hasFileAtRepoPath(const std::string& repoRootAbs, const std::string& repoRelPath) const;
    std::vector<std::string> getFileLinesAtRepoPath(
        const std::string& repoRootAbs,
        const std::string& repoRelPath) const;
    void setFileLinesAtRepoPath(
        const std::string& repoRootAbs,
        const std::string& repoRelPath,
        const std::vector<std::string>& lines);
    void removeFileAtRepoPath(const std::string& repoRootAbs, const std::string& repoRelPath);

    std::vector<FileEntry> collectAllFilesInSubtree(
        const std::string& repoRootAbs,
        const std::string& subRelDir) const;

    void applySnapshot(
        const std::string& repoRootAbs,
        const std::vector<FileEntry>& snapshot,
        const std::vector<FileEntry>& previousTrackedFiles);
};

#endif