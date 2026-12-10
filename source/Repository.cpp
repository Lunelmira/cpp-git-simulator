#include "Repository.hpp"
#include "GitException.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <functional>
#include <iomanip>
#include <queue>
#include <sstream>

Repository::Repository(const std::string& rootAbsPath)
    : repoRootAbs(rootAbsPath),
      currentBranch("main"),
      detachedHead(false),
      detachedCommitId(-1),
      nextCommitId(1),
      mergeInProgress(false),
      mergeTargetCommitId(-1) {
    branches.push_back(Branch("main", -1));
}

const std::string& Repository::getRootPath() const {
    return repoRootAbs;
}

int Repository::findBranchIndex(const std::string& name) const {
    for (std::size_t i = 0; i < branches.size(); ++i) {
        if (branches[i].getName() == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int Repository::findCommitIndex(int commitId) const {
    for (std::size_t i = 0; i < commits.size(); ++i) {
        if (commits[i].getId() == commitId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool Repository::containsInt(const std::vector<int>& values, int target) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i] == target) {
            return true;
        }
    }
    return false;
}

bool Repository::containsString(const std::vector<std::string>& values, const std::string& target) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i] == target) {
            return true;
        }
    }
    return false;
}

void Repository::removeString(std::vector<std::string>& values, const std::string& target) {
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (values[i] == target) {
            values.erase(values.begin() + static_cast<long>(i));
            return;
        }
    }
}

std::string Repository::getCurrentTimestamp() const {
    auto now = std::chrono::system_clock::now();
    std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf;
#if defined(_WIN32) || defined(_WIN64)
    localtime_s(&tmBuf, &nowTime);
#else
    localtime_r(&nowTime, &tmBuf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

bool Repository::hasHeadCommit() const {
    if (detachedHead) {
        return detachedCommitId != -1;
    }
    int idx = findBranchIndex(currentBranch);
    return idx != -1 && branches[static_cast<std::size_t>(idx)].getHeadCommitId() != -1;
}

int Repository::getHeadCommitId() const {
    if (!hasHeadCommit()) {
        throw GitException("Repository has no commits yet");
    }
    if (detachedHead) {
        return detachedCommitId;
    }
    int idx = findBranchIndex(currentBranch);
    return branches[static_cast<std::size_t>(idx)].getHeadCommitId();
}

std::vector<FileEntry> Repository::getHeadSnapshot() const {
    if (!hasHeadCommit()) {
        return {};
    }
    int headId = getHeadCommitId();
    int cIdx = findCommitIndex(headId);
    if (cIdx == -1) {
        throw GitException("Head commit not found");
    }
    return commits[static_cast<std::size_t>(cIdx)].getSnapshot();
}

bool Repository::isNumericOnlyName(const std::string& name) {
    if (name.empty()) {
        return false;
    }
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (name[i] < '0' || name[i] > '9') {
            return false;
        }
    }
    return true;
}

void Repository::validateBranchName(const std::string& name) {
    VirtualFileSystem::validateName(name);
    if (name == "HEAD") {
        throw GitException("Invalid branch name: 'HEAD'");
    }
    if (isNumericOnlyName(name)) {
        throw GitException("Branch name cannot consist only of digits: '" + name + "'");
    }
}

void Repository::markConflictResolved(const std::string& relPath) {
    if (mergeInProgress && containsString(conflictedFiles, relPath)) {
        removeString(conflictedFiles, relPath);
    }
}

void Repository::stageSingleFile(VirtualFileSystem& vfs, const std::string& localArg) {
    std::string relPath = vfs.toRepoRelativePath(repoRootAbs, localArg);
    bool inWorking = vfs.hasFileAtRepoPath(repoRootAbs, relPath);
    bool inStaging = staging.hasEntry(relPath) && !staging.isMarkedDeleted(relPath);
    bool isConflicted = mergeInProgress && containsString(conflictedFiles, relPath);

    if (!inWorking && !inStaging && !isConflicted) {
        throw GitException("pathspec '" + localArg + "' did not match any files");
    }

    if (inWorking) {
        std::vector<std::string> lines = vfs.getFileLinesAtRepoPath(repoRootAbs, relPath);
        staging.stageFilePresent(relPath, lines);
    } else {
        staging.stageFileDeleted(relPath);
    }
    markConflictResolved(relPath);
}

void Repository::stageAllInCurrentDir(VirtualFileSystem& vfs) {
    std::string subDir = vfs.getCurrentRepoRelativeDir(repoRootAbs);
    std::vector<FileEntry> currentSubFiles = vfs.collectAllFilesInSubtree(repoRootAbs, subDir);

    for (std::size_t i = 0; i < currentSubFiles.size(); ++i) {
        const std::string& p = currentSubFiles[i].getPath();
        staging.stageFilePresent(p, currentSubFiles[i].getLines());
        markConflictResolved(p);
    }

    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();
    for (std::size_t i = 0; i < stagedSnap.size(); ++i) {
        const std::string& p = stagedSnap[i].getPath();
        bool inPrefix = subDir.empty() ||
                        (p.compare(0, subDir.size(), subDir) == 0 &&
                         p.size() > subDir.size() &&
                         p[subDir.size()] == '/');
        if (inPrefix && !VirtualFileSystem::hasEntry(currentSubFiles, p)) {
            staging.stageFileDeleted(p);
            markConflictResolved(p);
        }
    }

    if (mergeInProgress) {
        std::vector<std::string> remainingConflicts = conflictedFiles;
        for (std::size_t i = 0; i < remainingConflicts.size(); ++i) {
            const std::string& p = remainingConflicts[i];
            bool inPrefix = subDir.empty() ||
                            (p.compare(0, subDir.size(), subDir) == 0 &&
                             p.size() > subDir.size() &&
                             p[subDir.size()] == '/');
            if (inPrefix && !vfs.hasFileAtRepoPath(repoRootAbs, p)) {
                staging.stageFileDeleted(p);
                markConflictResolved(p);
            }
        }
    }
}

void Repository::resetFile(VirtualFileSystem& vfs, const std::string& localArg) {
    std::string relPath = vfs.toRepoRelativePath(repoRootAbs, localArg);
    std::vector<FileEntry> headSnap = getHeadSnapshot();
    staging.unstageFile(relPath, headSnap);
}

bool Repository::hasStagedChanges() const {
    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();
    std::vector<FileEntry> headSnap = getHeadSnapshot();
    return !VirtualFileSystem::areSnapshotsEqual(stagedSnap, headSnap);
}

bool Repository::hasUnstagedChanges(const VirtualFileSystem& vfs) const {
    std::vector<FileEntry> wdFiles = vfs.collectAllFilesInSubtree(repoRootAbs, "");
    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();

    for (std::size_t i = 0; i < stagedSnap.size(); ++i) {
        const std::string& path = stagedSnap[i].getPath();
        int wdIdx = VirtualFileSystem::findEntryIndex(wdFiles, path);
        if (wdIdx == -1) {
            return true;
        }
        if (wdFiles[static_cast<std::size_t>(wdIdx)].getLines() != stagedSnap[i].getLines()) {
            return true;
        }
    }
    return false;
}

bool Repository::hasAnyUncommittedChanges(const VirtualFileSystem& vfs) const {
    return hasStagedChanges() || hasUnstagedChanges(vfs);
}

std::string Repository::commitChanges(
    const VirtualFileSystem& vfs,
    const std::string& message,
    const std::string& userName,
    const std::string& userEmail) {
    if (userName.empty() || userEmail.empty()) {
        throw GitException("Author identity unknown: please set user.name and user.email");
    }
    if (detachedHead) {
        throw GitException("Cannot commit in detached HEAD state");
    }
    if (mergeInProgress && !conflictedFiles.empty()) {
        throw GitException("Cannot commit while merge conflicts remain unresolved");
    }

    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();
    std::vector<FileEntry> headSnap = getHeadSnapshot();

    if (!mergeInProgress) {
        if (!hasHeadCommit()) {
            if (stagedSnap.empty()) {
                return "nothing to commit";
            }
        } else if (VirtualFileSystem::areSnapshotsEqual(stagedSnap, headSnap)) {
            if (!hasUnstagedChanges(vfs)) {
                return "nothing to commit, working tree clean";
            }
            return "no changes added to commit";
        }
    }

    int newId = nextCommitId++;
    std::vector<int> parents;
    if (hasHeadCommit()) {
        parents.push_back(getHeadCommitId());
    }
    if (mergeInProgress && mergeTargetCommitId != -1) {
        parents.push_back(mergeTargetCommitId);
    }

    Commit newCommit(
        newId,
        parents,
        message,
        userName,
        userEmail,
        getCurrentTimestamp(),
        stagedSnap);

    commits.push_back(newCommit);
    int bIdx = findBranchIndex(currentBranch);
    branches[static_cast<std::size_t>(bIdx)].setHeadCommitId(newId);
    staging.resetFromSnapshot(stagedSnap);

    mergeInProgress = false;
    mergeTargetCommitId = -1;
    conflictedFiles.clear();

    std::ostringstream oss;
    oss << "[" << currentBranch << " " << newId << "] " << message;
    return oss.str();
}

std::string Repository::getStatusOutput(const VirtualFileSystem& vfs) const {
    std::vector<FileEntry> wdFiles = vfs.collectAllFilesInSubtree(repoRootAbs, "");
    std::vector<FileEntry> headSnap = getHeadSnapshot();
    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();

    std::vector<std::string> stagedLines;
    std::vector<std::string> unstagedLines;
    std::vector<std::string> untrackedLines;

    std::vector<std::string> allKnownPaths;
    for (std::size_t i = 0; i < headSnap.size(); ++i) {
        if (!containsString(allKnownPaths, headSnap[i].getPath())) {
            allKnownPaths.push_back(headSnap[i].getPath());
        }
    }
    for (std::size_t i = 0; i < stagedSnap.size(); ++i) {
        if (!containsString(allKnownPaths, stagedSnap[i].getPath())) {
            allKnownPaths.push_back(stagedSnap[i].getPath());
        }
    }
    for (std::size_t i = 0; i < wdFiles.size(); ++i) {
        if (!containsString(allKnownPaths, wdFiles[i].getPath())) {
            allKnownPaths.push_back(wdFiles[i].getPath());
        }
    }
    for (std::size_t i = 0; i < conflictedFiles.size(); ++i) {
        if (!containsString(allKnownPaths, conflictedFiles[i])) {
            allKnownPaths.push_back(conflictedFiles[i]);
        }
    }

    for (std::size_t i = 0; i < allKnownPaths.size(); ++i) {
        const std::string& path = allKnownPaths[i];
        bool isConflict = mergeInProgress && containsString(conflictedFiles, path);
        bool inHead = VirtualFileSystem::hasEntry(headSnap, path);
        bool inStaged = VirtualFileSystem::hasEntry(stagedSnap, path);
        bool inWd = VirtualFileSystem::hasEntry(wdFiles, path);

        std::vector<std::string> headLines =
            inHead ? VirtualFileSystem::getEntryLines(headSnap, path) : std::vector<std::string>();
        std::vector<std::string> stagedLinesEntry =
            inStaged ? VirtualFileSystem::getEntryLines(stagedSnap, path) : std::vector<std::string>();
        std::vector<std::string> wdLinesEntry =
            inWd ? VirtualFileSystem::getEntryLines(wdFiles, path) : std::vector<std::string>();

        if (!isConflict) {
            if (!inHead && inStaged) {
                stagedLines.push_back("new file: " + path);
            } else if (inHead && inStaged && headLines != stagedLinesEntry) {
                stagedLines.push_back("modified: " + path);
            } else if (inHead && !inStaged) {
                stagedLines.push_back("deleted: " + path);
            }

            if (inStaged && inWd && wdLinesEntry != stagedLinesEntry) {
                unstagedLines.push_back("modified: " + path);
            } else if (inStaged && !inWd) {
                unstagedLines.push_back("deleted: " + path);
            }
        }

        if (!inStaged && !isConflict && inWd) {
            untrackedLines.push_back(path);
        }
    }

    std::vector<std::string> sortedConflicts = conflictedFiles;
    std::sort(sortedConflicts.begin(), sortedConflicts.end());
    std::sort(stagedLines.begin(), stagedLines.end());
    std::sort(unstagedLines.begin(), unstagedLines.end());
    std::sort(untrackedLines.begin(), untrackedLines.end());

    std::ostringstream oss;
    if (detachedHead) {
        oss << "HEAD detached at " << detachedCommitId << "\n";
    } else {
        oss << "On branch " << currentBranch << "\n";
    }

    if (sortedConflicts.empty() && stagedLines.empty() &&
        unstagedLines.empty() && untrackedLines.empty()) {
        if (mergeInProgress) {
            oss << "All conflicts fixed but you are still merging.";
        } else {
            oss << "nothing to commit, working tree clean";
        }
        return oss.str();
    }

    if (!sortedConflicts.empty()) {
        oss << "Unmerged paths:\n";
        for (std::size_t i = 0; i < sortedConflicts.size(); ++i) {
            oss << "both modified: " << sortedConflicts[i] << "\n";
        }
    }
    if (!stagedLines.empty()) {
        oss << "Staged changes:\n";
        for (std::size_t i = 0; i < stagedLines.size(); ++i) {
            oss << stagedLines[i] << "\n";
        }
    }
    if (!unstagedLines.empty()) {
        oss << "Modified (not staged):\n";
        for (std::size_t i = 0; i < unstagedLines.size(); ++i) {
            oss << unstagedLines[i] << "\n";
        }
    }
    if (!untrackedLines.empty()) {
        oss << "Untracked files:\n";
        for (std::size_t i = 0; i < untrackedLines.size(); ++i) {
            oss << untrackedLines[i] << "\n";
        }
    }

    std::string out = oss.str();
    if (!out.empty() && out.back() == '\n') {
        out.pop_back();
    }
    return out;
}

std::string Repository::getLogOutput() const {
    if (!hasHeadCommit()) {
        throw GitException("fatal: your current branch does not have any commits yet");
    }

    std::vector<int> visited;
    std::queue<int> q;
    int startId = getHeadCommitId();
    q.push(startId);
    visited.push_back(startId);

    while (!q.empty()) {
        int cur = q.front();
        q.pop();
        int cIdx = findCommitIndex(cur);
        const Commit& c = commits[static_cast<std::size_t>(cIdx)];
        const std::vector<int>& pIds = c.getParentIds();
        for (std::size_t i = 0; i < pIds.size(); ++i) {
            if (!containsInt(visited, pIds[i])) {
                visited.push_back(pIds[i]);
                q.push(pIds[i]);
            }
        }
    }

    std::sort(visited.begin(), visited.end(), std::greater<int>());

    std::ostringstream oss;
    for (std::size_t i = 0; i < visited.size(); ++i) {
        int cIdx = findCommitIndex(visited[i]);
        const Commit& c = commits[static_cast<std::size_t>(cIdx)];
        oss << "commit " << c.getId() << "\n";
        oss << "Author: " << c.getAuthorName() << " <" << c.getAuthorEmail() << ">\n";
        oss << "Date: " << c.getTimestamp() << "\n\n";
        oss << c.getMessage();
        if (i + 1 < visited.size()) {
            oss << "\n\n";
        }
    }
    return oss.str();
}

std::string Repository::listBranchesOutput() const {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < branches.size(); ++i) {
        names.push_back(branches[i].getName());
    }
    std::sort(names.begin(), names.end());

    std::ostringstream oss;
    for (std::size_t i = 0; i < names.size(); ++i) {
        bool isCurrent = (!detachedHead && names[i] == currentBranch);
        if (isCurrent) {
            oss << "* " << names[i];
        } else {
            oss << "  " << names[i];
        }
        if (i + 1 < names.size()) {
            oss << "\n";
        }
    }
    return oss.str();
}

void Repository::createBranch(const std::string& branchName) {
    if (!hasHeadCommit()) {
        throw GitException("Not a valid object name: cannot create branch before first commit");
    }
    validateBranchName(branchName);
    if (findBranchIndex(branchName) != -1) {
        throw GitException("A branch named '" + branchName + "' already exists");
    }
    branches.push_back(Branch(branchName, getHeadCommitId()));
}

void Repository::deleteBranch(const std::string& branchName) {
    if (mergeInProgress) {
        throw GitException("error: cannot delete branch while merge is in progress");
    }
    int idx = findBranchIndex(branchName);
    if (idx == -1) {
        throw GitException("error: branch '" + branchName + "' not found");
    }
    if (!detachedHead && currentBranch == branchName) {
        throw GitException("error: Cannot delete branch '" + branchName + "' checked out");
    }
    branches.erase(branches.begin() + idx);
}

std::string Repository::checkout(VirtualFileSystem& vfs, const std::string& target) {
    if (mergeInProgress || !conflictedFiles.empty()) {
        throw GitException("error: you need to resolve your current merge and commit before checkout");
    }

    if (hasAnyUncommittedChanges(vfs)) {
        throw GitException("error: Please commit or reset your local changes before checkout");
    }

    std::vector<FileEntry> wdFiles = vfs.collectAllFilesInSubtree(repoRootAbs, "");
    std::vector<FileEntry> headSnap = getHeadSnapshot();
    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();

    int bIdx = findBranchIndex(target);
    if (bIdx != -1) {
        if (!detachedHead && currentBranch == target) {
            return "Already on '" + target + "'";
        }
        int targetCommitId = branches[static_cast<std::size_t>(bIdx)].getHeadCommitId();
        if (targetCommitId == -1) {
            throw GitException("Target branch has no commits");
        }
        int cIdx = findCommitIndex(targetCommitId);
        const std::vector<FileEntry>& targetSnap =
            commits[static_cast<std::size_t>(cIdx)].getSnapshot();

        for (std::size_t i = 0; i < wdFiles.size(); ++i) {
            const std::string& fPath = wdFiles[i].getPath();
            bool isUntracked = !VirtualFileSystem::hasEntry(stagedSnap, fPath);
            if (isUntracked && VirtualFileSystem::hasEntry(targetSnap, fPath)) {
                throw GitException(
                    "error: untracked working tree file '" + fPath +
                    "' would be overwritten by checkout");
            }
        }

        vfs.applySnapshot(repoRootAbs, targetSnap, headSnap);
        staging.resetFromSnapshot(targetSnap);
        currentBranch = target;
        detachedHead = false;
        detachedCommitId = -1;
        return "Switched to branch '" + target + "'";
    }

    if (isNumericOnlyName(target)) {
        int commitId = std::stoi(target);
        int cIdx = findCommitIndex(commitId);
        if (cIdx == -1) {
            throw GitException("error: pathspec '" + target + "' did not match any commit");
        }
        const std::vector<FileEntry>& targetSnap =
            commits[static_cast<std::size_t>(cIdx)].getSnapshot();

        for (std::size_t i = 0; i < wdFiles.size(); ++i) {
            const std::string& fPath = wdFiles[i].getPath();
            bool isUntracked = !VirtualFileSystem::hasEntry(stagedSnap, fPath);
            if (isUntracked && VirtualFileSystem::hasEntry(targetSnap, fPath)) {
                throw GitException(
                    "error: untracked working tree file '" + fPath +
                    "' would be overwritten by checkout");
            }
        }

        vfs.applySnapshot(repoRootAbs, targetSnap, headSnap);
        staging.resetFromSnapshot(targetSnap);
        detachedHead = true;
        detachedCommitId = commitId;
        return "Note: switching to '" + target + "'.\nHEAD is now at " + target;
    }

    throw GitException("error: pathspec '" + target + "' did not match any branch or commit");
}

std::string Repository::diffFile(const VirtualFileSystem& vfs, const std::string& localArg) const {
    std::string relPath = vfs.toRepoRelativePath(repoRootAbs, localArg);
    if (!vfs.hasFileAtRepoPath(repoRootAbs, relPath)) {
        throw GitException("diff: file not found in working tree: " + localArg);
    }

    std::vector<std::string> oldLines;
    if (staging.hasEntry(relPath)) {
        if (staging.isMarkedDeleted(relPath)) {
            throw GitException("diff: file is marked deleted in staging: " + localArg);
        }
        oldLines = staging.getStagedLines(relPath);
    } else {
        std::vector<FileEntry> headSnap = getHeadSnapshot();
        if (!VirtualFileSystem::hasEntry(headSnap, relPath)) {
            throw GitException("diff: untracked file not in staging or HEAD: " + localArg);
        }
        oldLines = VirtualFileSystem::getEntryLines(headSnap, relPath);
    }

    std::vector<std::string> newLines = vfs.getFileLinesAtRepoPath(repoRootAbs, relPath);
    std::size_t maxLines = std::max(oldLines.size(), newLines.size());

    std::ostringstream oss;
    for (std::size_t i = 0; i < maxLines; ++i) {
        bool hasOld = (i < oldLines.size());
        bool hasNew = (i < newLines.size());

        if (hasOld && hasNew) {
            if (oldLines[i] != newLines[i]) {
                oss << "Line " << (i + 1) << ":\n";
                oss << "- " << oldLines[i] << "\n";
                oss << "+ " << newLines[i] << "\n";
            }
        } else if (hasOld && !hasNew) {
            oss << "Line " << (i + 1) << ":\n";
            oss << "- " << oldLines[i] << "\n";
        } else if (!hasOld && hasNew) {
            oss << "Line " << (i + 1) << ":\n";
            oss << "+ " << newLines[i] << "\n";
        }
    }

    std::string out = oss.str();
    if (!out.empty() && out.back() == '\n') {
        out.pop_back();
    }
    return out;
}

std::vector<int> Repository::collectAncestors(int startCommitId) const {
    std::vector<int> anc;
    if (findCommitIndex(startCommitId) == -1) {
        return anc;
    }
    std::queue<int> q;
    q.push(startCommitId);
    anc.push_back(startCommitId);

    while (!q.empty()) {
        int cur = q.front();
        q.pop();
        int cIdx = findCommitIndex(cur);
        const std::vector<int>& pIds = commits[static_cast<std::size_t>(cIdx)].getParentIds();
        for (std::size_t i = 0; i < pIds.size(); ++i) {
            if (!containsInt(anc, pIds[i])) {
                anc.push_back(pIds[i]);
                q.push(pIds[i]);
            }
        }
    }
    return anc;
}

bool Repository::isAncestor(int ancestorId, int descendantId) const {
    std::vector<int> anc = collectAncestors(descendantId);
    return containsInt(anc, ancestorId);
}

int Repository::findLowestCommonAncestor(int commitA, int commitB) const {
    if (findCommitIndex(commitA) == -1 || findCommitIndex(commitB) == -1) {
        return -1;
    }

    std::vector<int> nodesA;
    std::vector<int> distA;
    std::queue<int> qA;
    nodesA.push_back(commitA);
    distA.push_back(0);
    qA.push(commitA);

    while (!qA.empty()) {
        int cur = qA.front();
        qA.pop();
        int curDist = 0;
        for (std::size_t i = 0; i < nodesA.size(); ++i) {
            if (nodesA[i] == cur) {
                curDist = distA[i];
                break;
            }
        }
        int cIdx = findCommitIndex(cur);
        const std::vector<int>& pIds = commits[static_cast<std::size_t>(cIdx)].getParentIds();
        for (std::size_t i = 0; i < pIds.size(); ++i) {
            if (!containsInt(nodesA, pIds[i])) {
                nodesA.push_back(pIds[i]);
                distA.push_back(curDist + 1);
                qA.push(pIds[i]);
            }
        }
    }

    std::vector<int> nodesB;
    std::vector<int> distB;
    std::queue<int> qB;
    nodesB.push_back(commitB);
    distB.push_back(0);
    qB.push(commitB);

    int bestLca = -1;
    int bestTotalDist = -1;

    while (!qB.empty()) {
        int cur = qB.front();
        qB.pop();
        int curDistB = 0;
        for (std::size_t i = 0; i < nodesB.size(); ++i) {
            if (nodesB[i] == cur) {
                curDistB = distB[i];
                break;
            }
        }

        for (std::size_t i = 0; i < nodesA.size(); ++i) {
            if (nodesA[i] == cur) {
                int totalDist = distA[i] + curDistB;
                if (bestLca == -1 || totalDist < bestTotalDist ||
                    (totalDist == bestTotalDist && cur > bestLca)) {
                    bestLca = cur;
                    bestTotalDist = totalDist;
                }
                break;
            }
        }

        int cIdx = findCommitIndex(cur);
        const std::vector<int>& pIds = commits[static_cast<std::size_t>(cIdx)].getParentIds();
        for (std::size_t i = 0; i < pIds.size(); ++i) {
            if (!containsInt(nodesB, pIds[i])) {
                nodesB.push_back(pIds[i]);
                distB.push_back(curDistB + 1);
                qB.push(pIds[i]);
            }
        }
    }

    return bestLca;
}

std::vector<std::string> Repository::mergeLinesThreeWay(
    const std::vector<std::string>& baseLines,
    const std::vector<std::string>& oursLines,
    const std::vector<std::string>& theirsLines,
    const std::string& targetBranchName,
    bool& outHasConflict) {
    outHasConflict = false;

    const std::size_t nBase = baseLines.size();
    const std::size_t nOurs = oursLines.size();
    const std::size_t nTheirs = theirsLines.size();

    std::vector<std::vector<int>> dpBO(nBase + 1, std::vector<int>(nOurs + 1, 0));
    for (std::size_t i = nBase; i > 0; --i) {
        for (std::size_t j = nOurs; j > 0; --j) {
            if (baseLines[i - 1] == oursLines[j - 1]) {
                dpBO[i - 1][j - 1] = 1 + dpBO[i][j];
            } else {
                dpBO[i - 1][j - 1] = std::max(dpBO[i][j - 1], dpBO[i - 1][j]);
            }
        }
    }

    std::vector<int> baseToOurs(nBase, -1);
    {
        std::size_t i = 0;
        std::size_t j = 0;
        while (i < nBase && j < nOurs) {
            if (baseLines[i] == oursLines[j]) {
                baseToOurs[i] = static_cast<int>(j);
                ++i;
                ++j;
            } else if (dpBO[i + 1][j] >= dpBO[i][j + 1]) {
                ++i;
            } else {
                ++j;
            }
        }
    }

    std::vector<std::vector<int>> dpBT(nBase + 1, std::vector<int>(nTheirs + 1, 0));
    for (std::size_t i = nBase; i > 0; --i) {
        for (std::size_t j = nTheirs; j > 0; --j) {
            if (baseLines[i - 1] == theirsLines[j - 1]) {
                dpBT[i - 1][j - 1] = 1 + dpBT[i][j];
            } else {
                dpBT[i - 1][j - 1] = std::max(dpBT[i][j - 1], dpBT[i - 1][j]);
            }
        }
    }

    std::vector<int> baseToTheirs(nBase, -1);
    {
        std::size_t i = 0;
        std::size_t j = 0;
        while (i < nBase && j < nTheirs) {
            if (baseLines[i] == theirsLines[j]) {
                baseToTheirs[i] = static_cast<int>(j);
                ++i;
                ++j;
            } else if (dpBT[i + 1][j] >= dpBT[i][j + 1]) {
                ++i;
            } else {
                ++j;
            }
        }
    }

    std::vector<std::string> merged;
    std::size_t bIdx = 0;
    std::size_t oIdx = 0;
    std::size_t tIdx = 0;

    while (bIdx <= nBase) {
        std::size_t nextCommonB = nBase;
        while (nextCommonB > bIdx) {
            --nextCommonB;
        }
        nextCommonB = bIdx;
        while (nextCommonB < nBase &&
               (baseToOurs[nextCommonB] == -1 || baseToTheirs[nextCommonB] == -1)) {
            ++nextCommonB;
        }

        std::size_t targetO =
            (nextCommonB < nBase) ? static_cast<std::size_t>(baseToOurs[nextCommonB]) : nOurs;
        std::size_t targetT =
            (nextCommonB < nBase) ? static_cast<std::size_t>(baseToTheirs[nextCommonB]) : nTheirs;

        std::vector<std::string> segBase(baseLines.begin() + static_cast<long>(bIdx),
                                         baseLines.begin() + static_cast<long>(nextCommonB));
        std::vector<std::string> segOurs(oursLines.begin() + static_cast<long>(oIdx),
                                         oursLines.begin() + static_cast<long>(targetO));
        std::vector<std::string> segTheirs(theirsLines.begin() + static_cast<long>(tIdx),
                                           theirsLines.begin() + static_cast<long>(targetT));

        if (segOurs == segTheirs) {
            merged.insert(merged.end(), segOurs.begin(), segOurs.end());
        } else if (segOurs == segBase) {
            merged.insert(merged.end(), segTheirs.begin(), segTheirs.end());
        } else if (segTheirs == segBase) {
            merged.insert(merged.end(), segOurs.begin(), segOurs.end());
        } else {
            outHasConflict = true;
            merged.push_back("<<<<<<< HEAD");
            merged.insert(merged.end(), segOurs.begin(), segOurs.end());
            merged.push_back("=======");
            merged.insert(merged.end(), segTheirs.begin(), segTheirs.end());
            merged.push_back(">>>>>>> " + targetBranchName);
        }

        if (nextCommonB < nBase) {
            merged.push_back(baseLines[nextCommonB]);
            oIdx = targetO + 1;
            tIdx = targetT + 1;
            bIdx = nextCommonB + 1;
        } else {
            break;
        }
    }

    return merged;
}

std::string Repository::mergeBranch(
    VirtualFileSystem& vfs,
    const std::string& targetBranchName,
    const std::string& userName,
    const std::string& userEmail) {
    if (mergeInProgress || !conflictedFiles.empty()) {
        throw GitException("error: Merging is not possible because you have unmerged files");
    }
    if (detachedHead) {
        throw GitException("error: Cannot merge in detached HEAD state");
    }

    int targetBIdx = findBranchIndex(targetBranchName);
    if (targetBIdx == -1) {
        throw GitException("merge: " + targetBranchName + " - not something we can merge");
    }

    if (hasAnyUncommittedChanges(vfs)) {
        throw GitException("error: Your local changes to the following files would be overwritten by merge");
    }

    std::vector<FileEntry> wdFiles = vfs.collectAllFilesInSubtree(repoRootAbs, "");
    std::vector<FileEntry> headSnap = getHeadSnapshot();
    std::vector<FileEntry> stagedSnap = staging.buildSnapshot();

    int currentHeadId = getHeadCommitId();
    int targetHeadId = branches[static_cast<std::size_t>(targetBIdx)].getHeadCommitId();
    if (targetHeadId == -1) {
        throw GitException("Target branch has no commits");
    }

    if (currentHeadId == targetHeadId || isAncestor(targetHeadId, currentHeadId)) {
        return "Already up to date";
    }

    int targetCIdx = findCommitIndex(targetHeadId);
    const std::vector<FileEntry>& targetSnap =
        commits[static_cast<std::size_t>(targetCIdx)].getSnapshot();

    if (isAncestor(currentHeadId, targetHeadId)) {
        for (std::size_t i = 0; i < wdFiles.size(); ++i) {
            const std::string& fPath = wdFiles[i].getPath();
            bool isUntracked = !VirtualFileSystem::hasEntry(stagedSnap, fPath);
            if (isUntracked && VirtualFileSystem::hasEntry(targetSnap, fPath)) {
                throw GitException(
                    "error: untracked working tree file '" + fPath +
                    "' would be overwritten by merge");
            }
        }
        vfs.applySnapshot(repoRootAbs, targetSnap, headSnap);
        staging.resetFromSnapshot(targetSnap);
        int curBIdx = findBranchIndex(currentBranch);
        branches[static_cast<std::size_t>(curBIdx)].setHeadCommitId(targetHeadId);
        return "Fast-forward";
    }

    if (userName.empty() || userEmail.empty()) {
        throw GitException("Author identity unknown: please set user.name and user.email");
    }

    int lcaId = findLowestCommonAncestor(currentHeadId, targetHeadId);
    std::vector<FileEntry> baseSnap;
    if (lcaId != -1) {
        int baseCIdx = findCommitIndex(lcaId);
        baseSnap = commits[static_cast<std::size_t>(baseCIdx)].getSnapshot();
    }

    std::vector<std::string> allFiles;
    for (std::size_t i = 0; i < baseSnap.size(); ++i) {
        if (!containsString(allFiles, baseSnap[i].getPath())) {
            allFiles.push_back(baseSnap[i].getPath());
        }
    }
    for (std::size_t i = 0; i < headSnap.size(); ++i) {
        if (!containsString(allFiles, headSnap[i].getPath())) {
            allFiles.push_back(headSnap[i].getPath());
        }
    }
    for (std::size_t i = 0; i < targetSnap.size(); ++i) {
        if (!containsString(allFiles, targetSnap[i].getPath())) {
            allFiles.push_back(targetSnap[i].getPath());
        }
    }

    std::vector<FileEntry> workingResultSnapshot;
    std::vector<FileEntry> autoStagedSnapshot;
    std::vector<std::string> newConflicts;
    std::vector<std::string> conflictMessages;

    for (std::size_t fIdx = 0; fIdx < allFiles.size(); ++fIdx) {
        const std::string& filePath = allFiles[fIdx];
        bool inBase = VirtualFileSystem::hasEntry(baseSnap, filePath);
        bool inOurs = VirtualFileSystem::hasEntry(headSnap, filePath);
        bool inTheirs = VirtualFileSystem::hasEntry(targetSnap, filePath);

        std::vector<std::string> baseLines =
            inBase ? VirtualFileSystem::getEntryLines(baseSnap, filePath) : std::vector<std::string>();
        std::vector<std::string> oursLines =
            inOurs ? VirtualFileSystem::getEntryLines(headSnap, filePath) : std::vector<std::string>();
        std::vector<std::string> theirsLines =
            inTheirs ? VirtualFileSystem::getEntryLines(targetSnap, filePath) : std::vector<std::string>();

        if (inOurs == inTheirs && oursLines == theirsLines) {
            if (inOurs) {
                VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, oursLines);
                VirtualFileSystem::setEntryLines(autoStagedSnapshot, filePath, oursLines);
            }
            continue;
        }

        if (inBase && inOurs && oursLines == baseLines) {
            if (inTheirs) {
                VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, theirsLines);
                VirtualFileSystem::setEntryLines(autoStagedSnapshot, filePath, theirsLines);
            }
            continue;
        }

        if (inBase && inTheirs && theirsLines == baseLines) {
            if (inOurs) {
                VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, oursLines);
                VirtualFileSystem::setEntryLines(autoStagedSnapshot, filePath, oursLines);
            }
            continue;
        }

        if (!inBase && inOurs && !inTheirs) {
            VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, oursLines);
            VirtualFileSystem::setEntryLines(autoStagedSnapshot, filePath, oursLines);
            continue;
        }

        if (!inBase && !inOurs && inTheirs) {
            VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, theirsLines);
            VirtualFileSystem::setEntryLines(autoStagedSnapshot, filePath, theirsLines);
            continue;
        }

        if ((inOurs && !inTheirs) || (!inOurs && inTheirs)) {
            const std::vector<std::string>& survivingLines = inOurs ? oursLines : theirsLines;
            VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, survivingLines);
            if (!containsString(newConflicts, filePath)) {
                newConflicts.push_back(filePath);
            }
            conflictMessages.push_back("CONFLICT (modify/delete): " + filePath);
            continue;
        }

        bool hasLineConflict = false;
        std::vector<std::string> mergedLines = mergeLinesThreeWay(
            baseLines,
            oursLines,
            theirsLines,
            targetBranchName,
            hasLineConflict);

        VirtualFileSystem::setEntryLines(workingResultSnapshot, filePath, mergedLines);
        if (hasLineConflict) {
            if (!containsString(newConflicts, filePath)) {
                newConflicts.push_back(filePath);
            }
            conflictMessages.push_back("CONFLICT (content): Merge conflict in " + filePath);
        } else {
            VirtualFileSystem::setEntryLines(autoStagedSnapshot, filePath, mergedLines);
        }
    }

    for (std::size_t i = 0; i < wdFiles.size(); ++i) {
        const std::string& fPath = wdFiles[i].getPath();
        bool isUntracked = !VirtualFileSystem::hasEntry(stagedSnap, fPath);
        if (isUntracked && VirtualFileSystem::hasEntry(workingResultSnapshot, fPath)) {
            throw GitException(
                "error: untracked working tree file '" + fPath +
                "' would be overwritten by merge");
        }
    }

    vfs.applySnapshot(repoRootAbs, workingResultSnapshot, headSnap);
    staging.resetFromSnapshot(autoStagedSnapshot);

    if (!newConflicts.empty()) {
        mergeInProgress = true;
        mergeTargetCommitId = targetHeadId;
        conflictedFiles = newConflicts;

        std::sort(conflictMessages.begin(), conflictMessages.end());
        std::ostringstream oss;
        for (std::size_t i = 0; i < conflictMessages.size(); ++i) {
            oss << conflictMessages[i] << "\n";
        }
        oss << "Automatic merge failed; fix conflicts and then commit the result";
        return oss.str();
    }

    int newCommitId = nextCommitId++;
    std::vector<int> parents;
    parents.push_back(currentHeadId);
    parents.push_back(targetHeadId);
    std::string mergeMsg = "Merge branch '" + targetBranchName + "' into " + currentBranch;

    Commit mergeCommit(
        newCommitId,
        parents,
        mergeMsg,
        userName,
        userEmail,
        getCurrentTimestamp(),
        workingResultSnapshot);

    commits.push_back(mergeCommit);
    int curBIdx = findBranchIndex(currentBranch);
    branches[static_cast<std::size_t>(curBIdx)].setHeadCommitId(newCommitId);

    std::ostringstream oss;
    oss << "[" << currentBranch << " " << newCommitId << "] " << mergeMsg;
    return oss.str();
}