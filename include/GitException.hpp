#ifndef GIT_SIMULATOR_GIT_EXCEPTION_HPP
#define GIT_SIMULATOR_GIT_EXCEPTION_HPP

#include <stdexcept>
#include <string>

class GitException : public std::runtime_error {
public:
    explicit GitException(const std::string& message);
};

#endif