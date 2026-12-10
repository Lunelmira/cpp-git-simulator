#ifndef GIT_SIMULATOR_REPOSITORY_HPP
#define GIT_SIMULATOR_REPOSITORY_HPP

#include "Branch.hpp"
#include "Commit.hpp"
#include "StagingArea.hpp"
#include "VirtualFileSystem.hpp"

#include <string>
#include <vector>

class Repository {
private:
    std::string repoRootAbs;
    std::vector<Branch> branches;
    std::vector<Commit> commits;
    std::string currentBranch;
    bool detachedHead;
    int detachedCommitId;
    int nextCommitId;
    StagingArea staging;

    bool mergeInProgress;
    int mergeTargetCommitId;
    std::vector<std::string> conflictedFiles;

    int findBranchIndex(const std::string& name) const;
    int findCommitIndex(int commitId) const;
    static bool containsInt(const std::vector<int>& values, int target);
    static bool containsString(const std::vector<std::string>& values, const std::string& target);
    static void removeString(std::vector<std::string>& values, const std::string& target);

    std::string getCurrentTimestamp() const;
    bool hasHeadCommit() const;
    int getHeadCommitId() const;
    std::vector<FileEntry> getHeadSnapshot() const;

    bool hasStagedChanges() const;
    bool hasUnstagedChanges(const VirtualFileSystem& vfs) const;
    bool hasAnyUncommittedChanges(const VirtualFileSystem& vfs) const;

    static bool isNumericOnlyName(const std::string& name);
    static void validateBranchName(const std::string& name);

    std::vector<int> collectAncestors(int startCommitId) const;
    bool isAncestor(int ancestorId, int descendantId) const;
    int findLowestCommonAncestor(int commitA, int commitB) const;

    static std::vector<std::string> mergeLinesThreeWay(
        const std::vector<std::string>& baseLines,
        const std::vector<std::string>& oursLines,
        const std::vector<std::string>& theirsLines,
        const std::string& targetBranchName,
        bool& outHasConflict);

    void markConflictResolved(const std::string& relPath);

public:
    explicit Repository(const std::string& rootAbsPath);

    const std::string& getRootPath() const;

    void stageSingleFile(VirtualFileSystem& vfs, const std::string& localArg);
    void stageAllInCurrentDir(VirtualFileSystem& vfs);
    void resetFile(VirtualFileSystem& vfs, const std::string& localArg);

    std::string commitChanges(
        const VirtualFileSystem& vfs,
        const std::string& message,
        const std::string& userName,
        const std::string& userEmail);

    std::string getStatusOutput(const VirtualFileSystem& vfs) const;
    std::string getLogOutput() const;

    std::string listBranchesOutput() const;
    void createBranch(const std::string& branchName);
    void deleteBranch(const std::string& branchName);

    std::string checkout(VirtualFileSystem& vfs, const std::string& target);
    std::string diffFile(const VirtualFileSystem& vfs, const std::string& localArg) const;
    std::string mergeBranch(
        VirtualFileSystem& vfs,
        const std::string& targetBranchName,
        const std::string& userName,
        const std::string& userEmail);
};

#endif
