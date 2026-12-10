#include "CommandLineApp.hpp"
#include "GitException.hpp"

#include <iostream>
#include <sstream>
#include <utility>

CommandLineApp::CommandLineApp() : repo(nullptr) {}

CommandLineApp::CommandLineApp(const CommandLineApp& other)
    : vfs(other.vfs),
      repo(other.repo != nullptr ? new Repository(*other.repo) : nullptr),
      configUserName(other.configUserName),
      configUserEmail(other.configUserEmail) {}

void CommandLineApp::swap(CommandLineApp& other) noexcept {
    vfs.swap(other.vfs);
    std::swap(repo, other.repo);
    std::swap(configUserName, other.configUserName);
    std::swap(configUserEmail, other.configUserEmail);
}

CommandLineApp& CommandLineApp::operator=(CommandLineApp other) {
    swap(other);
    return *this;
}

CommandLineApp::~CommandLineApp() {
    delete repo;
    repo = nullptr;
}

std::vector<std::string> CommandLineApp::tokenize(const std::string& rawLine) const {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;
    char quoteChar = '\0';

    for (std::size_t i = 0; i < rawLine.size(); ++i) {
        char ch = rawLine[i];
        if (inQuotes) {
            if (ch == quoteChar) {
                inQuotes = false;
                quoteChar = '\0';
            } else {
                current.push_back(ch);
            }
        } else {
            if (ch == '"' || ch == '\'') {
                inQuotes = true;
                quoteChar = ch;
            } else if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == '\v' || ch == '\f') {
                if (!current.empty()) {
                    tokens.push_back(current);
                    current.clear();
                }
            } else {
                current.push_back(ch);
            }
        }
    }

    if (inQuotes) {
        throw GitException("Syntax error: unclosed quote");
    }
    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

Repository& CommandLineApp::requireRepo() {
    if (repo == nullptr) {
        throw GitException("fatal: not a git repository (or any of the parent directories)");
    }
    return *repo;
}

void CommandLineApp::handleShellCommand(
    const std::string& rawLine,
    const std::vector<std::string>& tokens) {
    const std::string& cmd = tokens[0];

    if (cmd == "pwd") {
        if (tokens.size() != 1) {
            throw GitException("pwd: too many arguments");
        }
        std::cout << vfs.pwd() << "\n";
    } else if (cmd == "mkdir") {
        if (tokens.size() != 2) {
            throw GitException("usage: mkdir <DIRECTORY_NAME>");
        }
        vfs.mkdir(tokens[1]);
    } else if (cmd == "cd") {
        if (tokens.size() != 2) {
            throw GitException("usage: cd <DIRECTORY_ADDRESS>");
        }
        vfs.cd(tokens[1]);
    } else if (cmd == "ls") {
        if (tokens.size() != 1) {
            throw GitException("ls: too many arguments");
        }
        std::vector<std::string> items = vfs.ls();
        for (std::size_t i = 0; i < items.size(); ++i) {
            std::cout << items[i] << "\n";
        }
    } else if (cmd == "touch") {
        if (tokens.size() != 2) {
            throw GitException("usage: touch <FILE_NAME>");
        }
        vfs.touch(tokens[1]);
    } else if (cmd == "cat") {
        if (tokens.size() != 2) {
            throw GitException("usage: cat <FILE_NAME>");
        }
        std::string content = vfs.cat(tokens[1]);
        if (!content.empty()) {
            std::cout << content << "\n";
        }
    } else if (cmd == "rm") {
        if (tokens.size() != 2) {
            throw GitException("usage: rm <FILE_NAME>");
        }
        vfs.rm(tokens[1]);
    } else if (cmd == "echo") {
        std::size_t appendPos = rawLine.find(">>");
        std::size_t overwritePos = rawLine.find('>');

        if (appendPos != std::string::npos) {
            std::string before = rawLine.substr(4, appendPos - 4);
            std::string after = rawLine.substr(appendPos + 2);
            std::vector<std::string> textToks = tokenize(before);
            std::vector<std::string> fileToks = tokenize(after);
            if (textToks.size() != 1 || fileToks.size() != 1) {
                throw GitException("usage: echo \"<TEXT>\" >> <FILE_NAME>");
            }
            vfs.writeFileAppend(fileToks[0], textToks[0]);
        } else if (overwritePos != std::string::npos) {
            std::string before = rawLine.substr(4, overwritePos - 4);
            std::string after = rawLine.substr(overwritePos + 1);
            std::vector<std::string> textToks = tokenize(before);
            std::vector<std::string> fileToks = tokenize(after);
            if (textToks.size() != 1 || fileToks.size() != 1) {
                throw GitException("usage: echo \"<TEXT>\" > <FILE_NAME>");
            }
            vfs.writeFileOverwrite(fileToks[0], textToks[0]);
        } else {
            throw GitException("usage: echo \"<TEXT>\" > <FILE_NAME> or >> <FILE_NAME>");
        }
    } else {
        throw GitException("Unknown command: '" + cmd + "'");
    }
}

void CommandLineApp::handleGitCommand(const std::vector<std::string>& tokens) {
    if (tokens.size() < 2) {
        throw GitException("usage: git <command> [<args>]");
    }
    const std::string& sub = tokens[1];

    if (sub == "config") {
        if (tokens.size() != 4) {
            throw GitException("usage: git config <user.name|user.email> \"<VALUE>\"");
        }
        if (tokens[2] == "user.name") {
            configUserName = tokens[3];
        } else if (tokens[2] == "user.email") {
            configUserEmail = tokens[3];
        } else {
            throw GitException("Invalid config key: '" + tokens[2] + "'");
        }
        return;
    }

    if (sub == "init") {
        if (tokens.size() != 2) {
            throw GitException("usage: git init");
        }
        if (repo != nullptr) {
            throw GitException("fatal: already a git repository");
        }
        std::string curAbs = vfs.pwd();
        repo = new Repository(curAbs);
        std::cout << "Initialized empty Git repository in " << curAbs << "\n";
        return;
    }

    Repository& activeRepo = requireRepo();

    if (sub == "add") {
        if (tokens.size() != 3) {
            throw GitException("usage: git add <FILE_NAME|.>");
        }
        if (tokens[2] == ".") {
            activeRepo.stageAllInCurrentDir(vfs);
        } else {
            activeRepo.stageSingleFile(vfs, tokens[2]);
        }
    } else if (sub == "reset") {
        if (tokens.size() != 3) {
            throw GitException("usage: git reset <FILE_NAME>");
        }
        activeRepo.resetFile(vfs, tokens[2]);
    } else if (sub == "commit") {
        if (tokens.size() != 4 || tokens[2] != "-m") {
            throw GitException("usage: git commit -m \"<MESSAGE>\"");
        }
        std::string result =
            activeRepo.commitChanges(vfs, tokens[3], configUserName, configUserEmail);
        std::cout << result << "\n";
    } else if (sub == "status") {
        if (tokens.size() != 2) {
            throw GitException("usage: git status");
        }
        std::cout << activeRepo.getStatusOutput(vfs) << "\n";
    } else if (sub == "log") {
        if (tokens.size() != 2) {
            throw GitException("usage: git log");
        }
        std::cout << activeRepo.getLogOutput() << "\n";
    } else if (sub == "branch") {
        if (tokens.size() == 2) {
            std::string out = activeRepo.listBranchesOutput();
            if (!out.empty()) {
                std::cout << out << "\n";
            }
        } else if (tokens.size() == 3) {
            activeRepo.createBranch(tokens[2]);
        } else if (tokens.size() == 4 && tokens[2] == "-d") {
            activeRepo.deleteBranch(tokens[3]);
        } else {
            throw GitException("usage: git branch [-d] [<BRANCH_NAME>]");
        }
    } else if (sub == "checkout") {
        if (tokens.size() != 3) {
            throw GitException("usage: git checkout <BRANCH_NAME|COMMIT_ID>");
        }
        std::string msg = activeRepo.checkout(vfs, tokens[2]);
        std::cout << msg << "\n";
    } else if (sub == "diff") {
        if (tokens.size() != 3) {
            throw GitException("usage: git diff <FILE_NAME>");
        }
        std::string diffOut = activeRepo.diffFile(vfs, tokens[2]);
        if (!diffOut.empty()) {
            std::cout << diffOut << "\n";
        }
    } else if (sub == "merge") {
        if (tokens.size() != 3) {
            throw GitException("usage: git merge <BRANCH_NAME>");
        }
        std::string mergeOut =
            activeRepo.mergeBranch(vfs, tokens[2], configUserName, configUserEmail);
        std::cout << mergeOut << "\n";
    } else {
        throw GitException("git: '" + sub + "' is not a git command");
    }
}

void CommandLineApp::run() {
    std::string line;
    while (true) {
        std::cout << "> ";
        if (!std::getline(std::cin, line)) {
            break;
        }
        try {
            std::vector<std::string> tokens = tokenize(line);
            if (tokens.empty()) {
                continue;
            }
            if (tokens[0] == "exit") {
                if (tokens.size() != 1) {
                    throw GitException("exit: too many arguments");
                }
                break;
            }
            if (tokens[0] == "git") {
                handleGitCommand(tokens);
            } else {
                handleShellCommand(line, tokens);
            }
        } catch (const GitException& ex) {
            std::cerr << ex.what() << "\n";
        } catch (const std::exception& ex) {
            std::cerr << "Error: " << ex.what() << "\n";
        }
    }
}