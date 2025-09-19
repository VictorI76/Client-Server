# Compiler
CXX = g++

# Compiler flags
CXXFLAGS = -Wall -g

# Target executables
TARGET_SERVER = server
TARGET_CLIENT = subscriber

# Source files
SRCS_SERVER = Server.cpp common.cpp
SRCS_CLIENT = Client.cpp common.cpp

# Object files
OBJS_SERVER = $(SRCS_SERVER:.cpp=.o)
OBJS_CLIENT = $(SRCS_CLIENT:.cpp=.o)

# Default rule
all: $(TARGET_SERVER) $(TARGET_CLIENT)

# Rule to build server
$(TARGET_SERVER): $(OBJS_SERVER)
	$(CXX) $(CXXFLAGS) -o $@ $^

# Rule to build client
$(TARGET_CLIENT): $(OBJS_CLIENT)
	$(CXX) $(CXXFLAGS) -o $@ $^

# Rule to compile .cpp to .o
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean rule
clean:
	rm -f $(TARGET_SERVER) $(TARGET_CLIENT) $(OBJS_SERVER) $(OBJS_CLIENT)
