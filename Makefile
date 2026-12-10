CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -pedantic -Iinclude

SRCS = source/GitException.cpp \
       source/FSNode.cpp \
       source/VirtualFileSystem.cpp \
       source/Commit.cpp \
       source/Branch.cpp \
       source/StagingArea.cpp \
       source/Repository.cpp \
       source/CommandLineApp.cpp \
       source/main.cpp

OBJS = $(SRCS:.cpp=.o)
TARGET = git_sim

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

source/%.o: source/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

.PHONY: all clean