#ifndef GIT_SIMULATOR_BRANCH_HPP
#define GIT_SIMULATOR_BRANCH_HPP

#include <string>

class Branch {
private:
    std::string branchName;
    int headCommitId;

public:
    Branch(const std::string& name, int commitId);

    const std::string& getName() const;
    int getHeadCommitId() const;
    void setHeadCommitId(int commitId);
};

#endif