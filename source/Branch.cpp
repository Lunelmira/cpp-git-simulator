#include "Branch.hpp"

Branch::Branch(const std::string& name, int commitId)
    : branchName(name), headCommitId(commitId) {}

const std::string& Branch::getName() const {
    return branchName;
}

int Branch::getHeadCommitId() const {
    return headCommitId;
}

void Branch::setHeadCommitId(int commitId) {
    headCommitId = commitId;
}