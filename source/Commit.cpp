#include "Commit.hpp"

Commit::Commit(
    int id,
    const std::vector<int>& parents,
    const std::string& msg,
    const std::string& author,
    const std::string& email,
    const std::string& timeStr,
    const std::vector<FileEntry>& snapshot)
    : commitId(id),
      parentIds(parents),
      message(msg),
      authorName(author),
      authorEmail(email),
      timestamp(timeStr),
      fileSnapshot(snapshot) {}

int Commit::getId() const {
    return commitId;
}

const std::vector<int>& Commit::getParentIds() const {
    return parentIds;
}

const std::string& Commit::getMessage() const {
    return message;
}

const std::string& Commit::getAuthorName() const {
    return authorName;
}

const std::string& Commit::getAuthorEmail() const {
    return authorEmail;
}

const std::string& Commit::getTimestamp() const {
    return timestamp;
}

const std::vector<FileEntry>& Commit::getSnapshot() const {
    return fileSnapshot;
}