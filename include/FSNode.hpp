#ifndef GIT_SIMULATOR_FS_NODE_HPP
#define GIT_SIMULATOR_FS_NODE_HPP

#include <string>
#include <vector>

class DirectoryNode;

class FSNode {
private:
    std::string nodeName;
    DirectoryNode* parentDir;

protected:
    void setName(const std::string& name);

public:
    FSNode(const std::string& name, DirectoryNode* parent);
    virtual ~FSNode() = default;

    const std::string& getName() const;
    DirectoryNode* getParent() const;
    void setParent(DirectoryNode* parent);

    virtual bool isDirectory() const = 0;
    virtual FSNode* cloneNode(DirectoryNode* newParent) const = 0;
};

class FileNode : public FSNode {
private:
    std::vector<std::string> lines;

public:
    FileNode(const std::string& name, DirectoryNode* parent);

    bool isDirectory() const override;
    FSNode* cloneNode(DirectoryNode* newParent) const override;

    const std::vector<std::string>& getLines() const;
    void setLines(const std::vector<std::string>& newLines);
    void overwriteText(const std::string& text);
    void appendLineText(const std::string& text);
    std::string getContentAsText() const;
};

class DirectoryNode : public FSNode {
private:
    std::vector<FSNode*> children;

    int findChildIndex(const std::string& name) const;
    void clearChildren();

public:
    DirectoryNode(const std::string& name, DirectoryNode* parent);
    DirectoryNode(const DirectoryNode& other);
    DirectoryNode& operator=(const DirectoryNode& other);
    ~DirectoryNode() override;

    bool isDirectory() const override;
    FSNode* cloneNode(DirectoryNode* newParent) const override;

    bool hasChild(const std::string& name) const;
    FSNode* getChild(const std::string& name) const;
    void addChild(FSNode* child);
    void removeChild(const std::string& name);
    const std::vector<FSNode*>& getChildren() const;
};

#endif