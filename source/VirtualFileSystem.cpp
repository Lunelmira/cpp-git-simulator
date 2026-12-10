#include "VirtualFileSystem.hpp"
#include "GitException.hpp"

#include <algorithm>
#include <sstream>
#include <utility>

FileEntry::FileEntry() : filePath("") {}

FileEntry::FileEntry(const std::string& path, const std::vector<std::string>& fileLines)
    : filePath(path), lines(fileLines) {}

const std::string& FileEntry::getPath() const {
    return filePath;
}

void FileEntry::setPath(const std::string& path) {
    filePath = path;
}

const std::vector<std::string>& FileEntry::getLines() const {
    return lines;
}

void FileEntry::setLines(const std::vector<std::string>& fileLines) {
    lines = fileLines;
}

bool FileEntry::operator==(const FileEntry& other) const {
    return filePath == other.filePath && lines == other.lines;
}

bool FileEntry::operator!=(const FileEntry& other) const {
    return !(*this == other);
}

VirtualFileSystem::VirtualFileSystem() {
    rootDir = new DirectoryNode("", nullptr);
    currentDir = rootDir;
}

DirectoryNode* VirtualFileSystem::resolveDirectoryFromRoot(
    DirectoryNode* root,
    const std::string& absPath) const {
    if (root == nullptr || absPath.empty() || absPath == "/") {
        return root;
    }
    DirectoryNode* cur = root;
    std::vector<std::string> parts = splitPath(absPath);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (!cur->hasChild(parts[i])) {
            return root;
        }
        FSNode* node = cur->getChild(parts[i]);
        if (!node->isDirectory()) {
            return root;
        }
        cur = static_cast<DirectoryNode*>(node);
    }
    return cur;
}

VirtualFileSystem::VirtualFileSystem(const VirtualFileSystem& other)
    : rootDir(nullptr), currentDir(nullptr) {
    std::string savedPath = other.pwd();
    rootDir = static_cast<DirectoryNode*>(other.rootDir->cloneNode(nullptr));
    currentDir = resolveDirectoryFromRoot(rootDir, savedPath);
}

void VirtualFileSystem::swap(VirtualFileSystem& other) noexcept {
    std::swap(rootDir, other.rootDir);
    std::swap(currentDir, other.currentDir);
}

VirtualFileSystem& VirtualFileSystem::operator=(VirtualFileSystem other) {
    swap(other);
    return *this;
}

VirtualFileSystem::~VirtualFileSystem() {
    delete rootDir;
    rootDir = nullptr;
    currentDir = nullptr;
}

int VirtualFileSystem::findEntryIndex(
    const std::vector<FileEntry>& entries,
    const std::string& path) {
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].getPath() == path) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool VirtualFileSystem::hasEntry(
    const std::vector<FileEntry>& entries,
    const std::string& path) {
    return findEntryIndex(entries, path) != -1;
}

std::vector<std::string> VirtualFileSystem::getEntryLines(
    const std::vector<FileEntry>& entries,
    const std::string& path) {
    int idx = findEntryIndex(entries, path);
    if (idx == -1) {
        throw GitException("Entry not found: " + path);
    }
    return entries[static_cast<std::size_t>(idx)].getLines();
}

void VirtualFileSystem::setEntryLines(
    std::vector<FileEntry>& entries,
    const std::string& path,
    const std::vector<std::string>& lines) {
    int idx = findEntryIndex(entries, path);
    if (idx != -1) {
        entries[static_cast<std::size_t>(idx)].setLines(lines);
    } else {
        entries.push_back(FileEntry(path, lines));
    }
}

void VirtualFileSystem::removeEntry(std::vector<FileEntry>& entries, const std::string& path) {
    int idx = findEntryIndex(entries, path);
    if (idx != -1) {
        entries.erase(entries.begin() + idx);
    }
}

bool VirtualFileSystem::areSnapshotsEqual(
    const std::vector<FileEntry>& a,
    const std::vector<FileEntry>& b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        int idxInB = findEntryIndex(b, a[i].getPath());
        if (idxInB == -1) {
            return false;
        }
        if (b[static_cast<std::size_t>(idxInB)].getLines() != a[i].getLines()) {
            return false;
        }
    }
    return true;
}

bool VirtualFileSystem::isAllowedAsciiChar(char ch) {
    bool isLower = (ch >= 'a' && ch <= 'z');
    bool isUpper = (ch >= 'A' && ch <= 'Z');
    bool isDigit = (ch >= '0' && ch <= '9');
    bool isSymbol = (ch == '_' || ch == '-' || ch == '.');
    return isLower || isUpper || isDigit || isSymbol;
}

void VirtualFileSystem::validateName(const std::string& name) {
    if (name.empty() || name == "." || name == "..") {
        throw GitException("Invalid name: '" + name + "'");
    }
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (!isAllowedAsciiChar(name[i])) {
            throw GitException("Invalid characters in name: '" + name + "'");
        }
    }
}

void VirtualFileSystem::validateRepoRelativePath(const std::string& relPath) {
    if (relPath.empty()) {
        throw GitException("Invalid path: empty path");
    }
    std::stringstream ss(relPath);
    std::string token;
    bool hasSegment = false;
    while (std::getline(ss, token, '/')) {
        if (token.empty()) {
            throw GitException("Invalid path: '" + relPath + "'");
        }
        validateName(token);
        hasSegment = true;
    }
    if (!hasSegment) {
        throw GitException("Invalid path: '" + relPath + "'");
    }
}

std::string VirtualFileSystem::normalizeRepoPath(const std::string& path) {
    std::vector<std::string> parts;
    std::stringstream ss(path);
    std::string token;
    while (std::getline(ss, token, '/')) {
        if (token.empty() || token == ".") {
            continue;
        }
        if (token == "..") {
            if (!parts.empty()) {
                parts.pop_back();
            }
        } else {
            parts.push_back(token);
        }
    }
    std::string result;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        result += parts[i];
        if (i + 1 < parts.size()) {
            result += "/";
        }
    }
    return result;
}

std::vector<std::string> VirtualFileSystem::splitPath(const std::string& path) const {
    std::vector<std::string> parts;
    std::stringstream ss(path);
    std::string token;
    while (std::getline(ss, token, '/')) {
        if (!token.empty()) {
            parts.push_back(token);
        }
    }
    return parts;
}

std::string VirtualFileSystem::nodeToAbsolutePath(const FSNode* node) const {
    if (node == nullptr || node == rootDir) {
        return "/";
    }
    std::vector<std::string> chain;
    const FSNode* cur = node;
    while (cur != nullptr && cur != rootDir) {
        chain.push_back(cur->getName());
        cur = cur->getParent();
    }
    std::reverse(chain.begin(), chain.end());
    std::string out = "/";
    for (std::size_t i = 0; i < chain.size(); ++i) {
        out += chain[i];
        if (i + 1 < chain.size()) {
            out += "/";
        }
    }
    return out;
}

std::string VirtualFileSystem::pwd() const {
    return nodeToAbsolutePath(currentDir);
}

void VirtualFileSystem::mkdir(const std::string& dirName) {
    validateName(dirName);
    if (currentDir->hasChild(dirName)) {
        throw GitException("mkdir: cannot create directory '" + dirName + "': File exists");
    }
    DirectoryNode* newDir = new DirectoryNode(dirName, currentDir);
    currentDir->addChild(newDir);
}

void VirtualFileSystem::cd(const std::string& address) {
    if (address.empty()) {
        throw GitException("cd: invalid path");
    }
    if (address == "/") {
        currentDir = rootDir;
        return;
    }

    DirectoryNode* candidate = (address[0] == '/') ? rootDir : currentDir;
    std::vector<std::string> parts = splitPath(address);

    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::string& part = parts[i];
        if (part == ".") {
            continue;
        }
        if (part == "..") {
            if (candidate->getParent() != nullptr) {
                candidate = candidate->getParent();
            }
            continue;
        }
        if (!candidate->hasChild(part)) {
            throw GitException("cd: no such file or directory: " + address);
        }
        FSNode* nextNode = candidate->getChild(part);
        if (!nextNode->isDirectory()) {
            throw GitException("cd: not a directory: " + address);
        }
        candidate = static_cast<DirectoryNode*>(nextNode);
    }

    currentDir = candidate;
}

std::vector<std::string> VirtualFileSystem::ls() const {
    std::vector<std::string> names;
    const std::vector<FSNode*>& kids = currentDir->getChildren();
    for (std::size_t i = 0; i < kids.size(); ++i) {
        names.push_back(kids[i]->getName());
    }
    std::sort(names.begin(), names.end());
    return names;
}

void VirtualFileSystem::touch(const std::string& fileName) {
    validateName(fileName);
    if (currentDir->hasChild(fileName)) {
        FSNode* existing = currentDir->getChild(fileName);
        if (existing->isDirectory()) {
            throw GitException("touch: '" + fileName + "' is a directory");
        }
        return;
    }
    FileNode* file = new FileNode(fileName, currentDir);
    currentDir->addChild(file);
}

void VirtualFileSystem::writeFileOverwrite(const std::string& fileName, const std::string& text) {
    validateName(fileName);
    FileNode* file = nullptr;
    if (currentDir->hasChild(fileName)) {
        FSNode* existing = currentDir->getChild(fileName);
        if (existing->isDirectory()) {
            throw GitException("cannot overwrite directory: '" + fileName + "'");
        }
        file = static_cast<FileNode*>(existing);
    } else {
        file = new FileNode(fileName, currentDir);
        currentDir->addChild(file);
    }
    file->overwriteText(text);
}

void VirtualFileSystem::writeFileAppend(const std::string& fileName, const std::string& text) {
    validateName(fileName);
    FileNode* file = nullptr;
    if (currentDir->hasChild(fileName)) {
        FSNode* existing = currentDir->getChild(fileName);
        if (existing->isDirectory()) {
            throw GitException("cannot append to directory: '" + fileName + "'");
        }
        file = static_cast<FileNode*>(existing);
    } else {
        file = new FileNode(fileName, currentDir);
        currentDir->addChild(file);
    }
    file->appendLineText(text);
}

std::string VirtualFileSystem::cat(const std::string& fileName) const {
    if (!currentDir->hasChild(fileName)) {
        throw GitException("cat: " + fileName + ": No such file");
    }
    FSNode* node = currentDir->getChild(fileName);
    if (node->isDirectory()) {
        throw GitException("cat: " + fileName + ": Is a directory");
    }
    FileNode* file = static_cast<FileNode*>(node);
    return file->getContentAsText();
}

void VirtualFileSystem::rm(const std::string& fileName) {
    if (!currentDir->hasChild(fileName)) {
        throw GitException("rm: cannot remove '" + fileName + "': No such file");
    }
    FSNode* node = currentDir->getChild(fileName);
    if (node->isDirectory()) {
        throw GitException("rm: cannot remove '" + fileName + "': Is a directory");
    }
    currentDir->removeChild(fileName);
}

bool VirtualFileSystem::isInsideRepo(const std::string& repoRootAbs) const {
    std::string curAbs = pwd();
    if (repoRootAbs == "/") {
        return true;
    }
    if (curAbs == repoRootAbs) {
        return true;
    }
    return curAbs.compare(0, repoRootAbs.size(), repoRootAbs) == 0 &&
           curAbs.size() > repoRootAbs.size() &&
           curAbs[repoRootAbs.size()] == '/';
}

std::string VirtualFileSystem::getCurrentRepoRelativeDir(const std::string& repoRootAbs) const {
    if (!isInsideRepo(repoRootAbs)) {
        throw GitException("fatal: current working directory is outside the repository");
    }
    std::string curAbs = pwd();
    if (curAbs == repoRootAbs) {
        return "";
    }
    if (repoRootAbs == "/") {
        return curAbs.substr(1);
    }
    return curAbs.substr(repoRootAbs.size() + 1);
}

std::string VirtualFileSystem::toRepoRelativePath(
    const std::string& repoRootAbs,
    const std::string& localName) const {
    if (localName.empty() || localName[0] == '/') {
        throw GitException("Invalid path: '" + localName + "'");
    }
    std::string relDir = getCurrentRepoRelativeDir(repoRootAbs);
    std::string combined = relDir.empty() ? localName : (relDir + "/" + localName);
    std::string normalized = normalizeRepoPath(combined);
    validateRepoRelativePath(normalized);
    return normalized;
}

bool VirtualFileSystem::hasFileAtRepoPath(
    const std::string& repoRootAbs,
    const std::string& repoRelPath) const {
    std::string cleanRel = normalizeRepoPath(repoRelPath);
    if (cleanRel.empty()) {
        return false;
    }
    DirectoryNode* repoRoot = rootDir;
    if (repoRootAbs != "/") {
        std::vector<std::string> rootParts = splitPath(repoRootAbs);
        for (std::size_t i = 0; i < rootParts.size(); ++i) {
            if (!repoRoot->hasChild(rootParts[i]) || !repoRoot->getChild(rootParts[i])->isDirectory()) {
                return false;
            }
            repoRoot = static_cast<DirectoryNode*>(repoRoot->getChild(rootParts[i]));
        }
    }

    std::vector<std::string> parts = splitPath(cleanRel);
    DirectoryNode* cur = repoRoot;
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        if (!cur->hasChild(parts[i]) || !cur->getChild(parts[i])->isDirectory()) {
            return false;
        }
        cur = static_cast<DirectoryNode*>(cur->getChild(parts[i]));
    }
    const std::string& fileName = parts.back();
    if (!cur->hasChild(fileName) || cur->getChild(fileName)->isDirectory()) {
        return false;
    }
    return true;
}

std::vector<std::string> VirtualFileSystem::getFileLinesAtRepoPath(
    const std::string& repoRootAbs,
    const std::string& repoRelPath) const {
    if (!hasFileAtRepoPath(repoRootAbs, repoRelPath)) {
        throw GitException("File not found in working tree: " + repoRelPath);
    }
    std::string cleanRel = normalizeRepoPath(repoRelPath);
    DirectoryNode* repoRoot = rootDir;
    if (repoRootAbs != "/") {
        std::vector<std::string> rootParts = splitPath(repoRootAbs);
        for (std::size_t i = 0; i < rootParts.size(); ++i) {
            repoRoot = static_cast<DirectoryNode*>(repoRoot->getChild(rootParts[i]));
        }
    }
    std::vector<std::string> parts = splitPath(cleanRel);
    DirectoryNode* cur = repoRoot;
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        cur = static_cast<DirectoryNode*>(cur->getChild(parts[i]));
    }
    FileNode* file = static_cast<FileNode*>(cur->getChild(parts.back()));
    return file->getLines();
}

void VirtualFileSystem::setFileLinesAtRepoPath(
    const std::string& repoRootAbs,
    const std::string& repoRelPath,
    const std::vector<std::string>& lines) {
    std::string cleanRel = normalizeRepoPath(repoRelPath);
    validateRepoRelativePath(cleanRel);

    DirectoryNode* repoRoot = rootDir;
    if (repoRootAbs != "/") {
        std::vector<std::string> rootParts = splitPath(repoRootAbs);
        for (std::size_t i = 0; i < rootParts.size(); ++i) {
            repoRoot = static_cast<DirectoryNode*>(repoRoot->getChild(rootParts[i]));
        }
    }
    std::vector<std::string> parts = splitPath(cleanRel);
    DirectoryNode* cur = repoRoot;
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        if (!cur->hasChild(parts[i])) {
            DirectoryNode* sub = new DirectoryNode(parts[i], cur);
            cur->addChild(sub);
            cur = sub;
        } else {
            FSNode* node = cur->getChild(parts[i]);
            if (!node->isDirectory()) {
                throw GitException("Path component is not a directory: " + parts[i]);
            }
            cur = static_cast<DirectoryNode*>(node);
        }
    }
    const std::string& fileName = parts.back();
    validateName(fileName);
    if (cur->hasChild(fileName)) {
        FSNode* node = cur->getChild(fileName);
        if (node->isDirectory()) {
            throw GitException("Target is a directory: " + fileName);
        }
        static_cast<FileNode*>(node)->setLines(lines);
    } else {
        FileNode* file = new FileNode(fileName, cur);
        file->setLines(lines);
        cur->addChild(file);
    }
}

void VirtualFileSystem::removeFileAtRepoPath(
    const std::string& repoRootAbs,
    const std::string& repoRelPath) {
    if (!hasFileAtRepoPath(repoRootAbs, repoRelPath)) {
        return;
    }
    std::string cleanRel = normalizeRepoPath(repoRelPath);
    DirectoryNode* repoRoot = rootDir;
    if (repoRootAbs != "/") {
        std::vector<std::string> rootParts = splitPath(repoRootAbs);
        for (std::size_t i = 0; i < rootParts.size(); ++i) {
            repoRoot = static_cast<DirectoryNode*>(repoRoot->getChild(rootParts[i]));
        }
    }
    std::vector<std::string> parts = splitPath(cleanRel);
    DirectoryNode* cur = repoRoot;
    for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
        cur = static_cast<DirectoryNode*>(cur->getChild(parts[i]));
    }
    cur->removeChild(parts.back());
}

void VirtualFileSystem::collectFilesRecursive(
    const DirectoryNode* dir,
    const std::string& currentRelPath,
    std::vector<FileEntry>& outFiles) const {
    const std::vector<FSNode*>& kids = dir->getChildren();
    for (std::size_t i = 0; i < kids.size(); ++i) {
        FSNode* child = kids[i];
        std::string childRel =
            currentRelPath.empty() ? child->getName() : (currentRelPath + "/" + child->getName());
        if (child->isDirectory()) {
            collectFilesRecursive(static_cast<const DirectoryNode*>(child), childRel, outFiles);
        } else {
            outFiles.push_back(FileEntry(childRel, static_cast<const FileNode*>(child)->getLines()));
        }
    }
}

std::vector<FileEntry> VirtualFileSystem::collectAllFilesInSubtree(
    const std::string& repoRootAbs,
    const std::string& subRelDir) const {
    std::vector<FileEntry> result;
    DirectoryNode* repoRoot = rootDir;
    if (repoRootAbs != "/") {
        std::vector<std::string> rootParts = splitPath(repoRootAbs);
        for (std::size_t i = 0; i < rootParts.size(); ++i) {
            if (!repoRoot->hasChild(rootParts[i]) || !repoRoot->getChild(rootParts[i])->isDirectory()) {
                return result;
            }
            repoRoot = static_cast<DirectoryNode*>(repoRoot->getChild(rootParts[i]));
        }
    }

    std::string cleanSub = normalizeRepoPath(subRelDir);
    DirectoryNode* targetDir = repoRoot;
    if (!cleanSub.empty()) {
        std::vector<std::string> subParts = splitPath(cleanSub);
        for (std::size_t i = 0; i < subParts.size(); ++i) {
            if (!targetDir->hasChild(subParts[i]) || !targetDir->getChild(subParts[i])->isDirectory()) {
                return result;
            }
            targetDir = static_cast<DirectoryNode*>(targetDir->getChild(subParts[i]));
        }
    }

    collectFilesRecursive(targetDir, cleanSub, result);
    return result;
}

void VirtualFileSystem::applySnapshot(
    const std::string& repoRootAbs,
    const std::vector<FileEntry>& snapshot,
    const std::vector<FileEntry>& previousTrackedFiles) {
    for (std::size_t i = 0; i < previousTrackedFiles.size(); ++i) {
        if (!hasEntry(snapshot, previousTrackedFiles[i].getPath())) {
            removeFileAtRepoPath(repoRootAbs, previousTrackedFiles[i].getPath());
        }
    }
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        setFileLinesAtRepoPath(repoRootAbs, snapshot[i].getPath(), snapshot[i].getLines());
    }
}