#include "FSNode.hpp"
#include "GitException.hpp"

#include <sstream>

FSNode::FSNode(const std::string& name, DirectoryNode* parent)
    : nodeName(name), parentDir(parent) {}

void FSNode::setName(const std::string& name) {
    nodeName = name;
}

const std::string& FSNode::getName() const {
    return nodeName;
}

DirectoryNode* FSNode::getParent() const {
    return parentDir;
}

void FSNode::setParent(DirectoryNode* parent) {
    parentDir = parent;
}

FileNode::FileNode(const std::string& name, DirectoryNode* parent)
    : FSNode(name, parent) {}

bool FileNode::isDirectory() const {
    return false;
}

FSNode* FileNode::cloneNode(DirectoryNode* newParent) const {
    FileNode* copy = new FileNode(getName(), newParent);
    copy->setLines(lines);
    return copy;
}

const std::vector<std::string>& FileNode::getLines() const {
    return lines;
}

void FileNode::setLines(const std::vector<std::string>& newLines) {
    lines = newLines;
}

void FileNode::overwriteText(const std::string& text) {
    lines.clear();
    std::stringstream ss(text);
    std::string line;
    bool anyLine = false;
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
        anyLine = true;
    }
    if (!anyLine && !text.empty()) {
        lines.push_back(text);
    } else if (!text.empty() && text.back() == '\n') {
        lines.push_back("");
    }
}

void FileNode::appendLineText(const std::string& text) {
    std::stringstream ss(text);
    std::string line;
    bool anyLine = false;
    while (std::getline(ss, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
        anyLine = true;
    }
    if (!anyLine) {
        lines.push_back(text);
    }
}

std::string FileNode::getContentAsText() const {
    std::string result;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        result += lines[i];
        if (i + 1 < lines.size()) {
            result += "\n";
        }
    }
    return result;
}

DirectoryNode::DirectoryNode(const std::string& name, DirectoryNode* parent)
    : FSNode(name, parent) {}

void DirectoryNode::clearChildren() {
    for (std::size_t i = 0; i < children.size(); ++i) {
        delete children[i];
    }
    children.clear();
}

DirectoryNode::DirectoryNode(const DirectoryNode& other)
    : FSNode(other.getName(), nullptr) {
    try {
        for (std::size_t i = 0; i < other.children.size(); ++i) {
            FSNode* cloned = other.children[i]->cloneNode(this);
            children.push_back(cloned);
        }
    } catch (...) {
        clearChildren();
        throw;
    }
}

DirectoryNode& DirectoryNode::operator=(const DirectoryNode& other) {
    if (this == &other) {
        return *this;
    }
    std::vector<FSNode*> newChildren;
    try {
        for (std::size_t i = 0; i < other.children.size(); ++i) {
            FSNode* cloned = other.children[i]->cloneNode(this);
            newChildren.push_back(cloned);
        }
    } catch (...) {
        for (std::size_t i = 0; i < newChildren.size(); ++i) {
            delete newChildren[i];
        }
        throw;
    }

    clearChildren();
    setName(other.getName());
    children = newChildren;
    return *this;
}

DirectoryNode::~DirectoryNode() {
    clearChildren();
}

bool DirectoryNode::isDirectory() const {
    return true;
}

FSNode* DirectoryNode::cloneNode(DirectoryNode* newParent) const {
    DirectoryNode* copy = new DirectoryNode(getName(), newParent);
    try {
        for (std::size_t i = 0; i < children.size(); ++i) {
            FSNode* clonedChild = children[i]->cloneNode(copy);
            copy->addChild(clonedChild);
        }
    } catch (...) {
        delete copy;
        throw;
    }
    return copy;
}

int DirectoryNode::findChildIndex(const std::string& name) const {
    for (std::size_t i = 0; i < children.size(); ++i) {
        if (children[i]->getName() == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool DirectoryNode::hasChild(const std::string& name) const {
    return findChildIndex(name) != -1;
}

FSNode* DirectoryNode::getChild(const std::string& name) const {
    int idx = findChildIndex(name);
    if (idx == -1) {
        throw GitException("No such file or directory: " + name);
    }
    return children[static_cast<std::size_t>(idx)];
}

void DirectoryNode::addChild(FSNode* child) {
    if (child == nullptr) {
        throw GitException("Cannot add null filesystem node");
    }
    child->setParent(this);
    int idx = findChildIndex(child->getName());
    if (idx != -1) {
        FSNode* old = children[static_cast<std::size_t>(idx)];
        if (old != child) {
            delete old;
        }
        children[static_cast<std::size_t>(idx)] = child;
    } else {
        children.push_back(child);
    }
}

void DirectoryNode::removeChild(const std::string& name) {
    int idx = findChildIndex(name);
    if (idx == -1) {
        throw GitException("No such file or directory: " + name);
    }
    std::size_t uIdx = static_cast<std::size_t>(idx);
    delete children[uIdx];
    children.erase(children.begin() + static_cast<long>(uIdx));
}

const std::vector<FSNode*>& DirectoryNode::getChildren() const {
    return children;
}