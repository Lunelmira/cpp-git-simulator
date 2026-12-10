#include "GitException.hpp"

GitException::GitException(const std::string& message)
    : std::runtime_error(message) {}