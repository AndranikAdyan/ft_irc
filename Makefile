NAME = ircserv

CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -MMD -MP -Iinclude

OBJ_DIR = obj

SRCS = src/main.cpp \
       src/Client.cpp \
       src/Channel.cpp \
       src/utils.cpp \
       src/server/Server.cpp \
       src/server/ServerLoop.cpp \
       src/server/ServerClients.cpp \
       src/server/ServerReplies.cpp \
       src/commands/Pass.cpp \
       src/commands/Nick.cpp \
       src/commands/User.cpp \
       src/commands/Cap.cpp \
       src/commands/Ping.cpp \
       src/commands/Quit.cpp \
       src/commands/Join.cpp \
       src/commands/Part.cpp \
       src/commands/Privmsg.cpp \
       src/commands/Kick.cpp \
       src/commands/Invite.cpp \
       src/commands/Topic.cpp \
       src/commands/Mode.cpp \
       src/commands/Who.cpp \
       src/commands/Names.cpp

OBJS = $(SRCS:%.cpp=$(OBJ_DIR)/%.o)
DEPS = $(OBJS:.o=.d)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

$(OBJ_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

-include $(DEPS)

.PHONY: all clean fclean re
