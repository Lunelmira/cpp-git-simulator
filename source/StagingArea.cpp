#include "StagingArea.hpp"
#include "GitException.hpp"

StagedItem::StagedItem(
    const std::string& path,
    bool isDeleted,
    const std::vector<std::string>& fileLines)
    : filePath(path), deletedFlag(isDeleted), lines(fileLines) {}

const std::string& StagedItem::getPath() const {
    return filePath;
}

bool StagedItem::isDeleted() const {
    return deletedFlag;
}

void StagedItem::setDeleted(bool flag) {
    deletedFlag = flag;
}

const std::vector<std::string>& StagedItem::getLines() const {
    return lines;
}

void StagedItem::setLines(const std::vector<std::string>& fileLines) {
    lines = fileLines;
}

int StagingArea::findItemIndex(const std::string& path) const {
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (items[i].getPath() == path) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void StagingArea::resetFromSnapshot(const std::vector<FileEntry>& snapshot) {
    items.clear();
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        items.push_back(StagedItem(snapshot[i].getPath(), false, snapshot[i].getLines()));
    }
}

void StagingArea::stageFilePresent(const std::string& path, const std::vector<std::string>& lines) {
    int idx = findItemIndex(path);
    if (idx != -1) {
        items[static_cast<std::size_t>(idx)].setDeleted(false);
        items[static_cast<std::size_t>(idx)].setLines(lines);
    } else {
        items.push_back(StagedItem(path, false, lines));
    }
}

void StagingArea::stageFileDeleted(const std::string& path) {
    std::vector<std::string> emptyLines;
    int idx = findItemIndex(path);
    if (idx != -1) {
        items[static_cast<std::size_t>(idx)].setDeleted(true);
        items[static_cast<std::size_t>(idx)].setLines(emptyLines);
    } else {
        items.push_back(StagedItem(path, true, emptyLines));
    }
}

void StagingArea::unstageFile(
    const std::string& path,
    const std::vector<FileEntry>& baseSnapshot) {
    int idx = findItemIndex(path);
    if (VirtualFileSystem::hasEntry(baseSnapshot, path)) {
        std::vector<std::string> baseLines = VirtualFileSystem::getEntryLines(baseSnapshot, path);
        if (idx != -1) {
            items[static_cast<std::size_t>(idx)].setDeleted(false);
            items[static_cast<std::size_t>(idx)].setLines(baseLines);
        } else {
            items.push_back(StagedItem(path, false, baseLines));
        }
    } else if (idx != -1) {
        items.erase(items.begin() + idx);
    }
}

bool StagingArea::hasEntry(const std::string& path) const {
    return findItemIndex(path) != -1;
}

bool StagingArea::isMarkedDeleted(const std::string& path) const {
    int idx = findItemIndex(path);
    if (idx == -1) {
        return false;
    }
    return items[static_cast<std::size_t>(idx)].isDeleted();
}

const std::vector<std::string>& StagingArea::getStagedLines(const std::string& path) const {
    int idx = findItemIndex(path);
    if (idx == -1 || items[static_cast<std::size_t>(idx)].isDeleted()) {
        throw GitException("File is not staged with content: " + path);
    }
    return items[static_cast<std::size_t>(idx)].getLines();
}

std::vector<FileEntry> StagingArea::buildSnapshot() const {
    std::vector<FileEntry> snap;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (!items[i].isDeleted()) {
            snap.push_back(FileEntry(items[i].getPath(), items[i].getLines()));
        }
    }
    return snap;
}