#ifndef IRC_SERVER_HPP
#define IRC_SERVER_HPP

#include <map>
#include <set>
#include <string>
#include <vector>
#include <poll.h>

#include "Channel.hpp"
#include "Client.hpp"

struct ModeChange {
    char flag;
    bool adding;
    std::string argument;
    int target;
    std::size_t limit;
};

class IrcServer {
public:
    IrcServer(unsigned short port, const std::string &password);
    ~IrcServer();

    bool start();
    void run();
    void stop();

private:
    IrcServer(const IrcServer &);
    IrcServer &operator=(const IrcServer &);

    int _listenFd;
    unsigned short _port;
    std::string _password;
    std::string _creationDate;
    bool _running;
    bool _acceptPaused;
    std::map<int, Client> _clients;
    std::map<std::string, Channel> _channels;

    bool setupSocket();
    void acceptClient();
    void handleReadable(int fd);
    void handleWritable(int fd);
    void processInput(Client &client);
    void processLine(int fd, const std::string &line);
    void handleCommand(int fd, const std::string &command,
                       const std::vector<std::string> &params);
    void handleRegistration(int fd, const std::string &command,
                            const std::vector<std::string> &params);
    void handleJoin(int fd, const std::vector<std::string> &params);
    void joinChannel(int fd, const std::string &name,
                     const std::string &password);
    void handlePart(int fd, const std::vector<std::string> &params);
    void handlePrivmsg(int fd, const std::vector<std::string> &params,
                       bool notice);
    void sendMessage(int fd, const std::string &target,
                     const std::string &text, bool notice);
    void handleKick(int fd, const std::vector<std::string> &params);
    void handleInvite(int fd, const std::vector<std::string> &params);
    void handleTopic(int fd, const std::vector<std::string> &params);
    void handleMode(int fd, const std::vector<std::string> &params);
    bool parseModeChanges(int fd, const Channel &channel,
                          const std::vector<std::string> &params,
                          std::vector<ModeChange> &changes);
    void applyModeChange(Channel &channel, const ModeChange &change);
    static std::string modeString(const Channel &channel, bool withArguments);
    static bool parseLimit(const std::string &value, std::size_t &limit);
    void handleUserMode(int fd, const std::vector<std::string> &params);
    void handleWho(int fd, const std::vector<std::string> &params);
    void handleNames(int fd, const std::vector<std::string> &params);
    void sendNames(int fd, const Channel &channel);
    void sendWhoReply(int fd, const std::string &channelName,
                      const Client &target, bool isOp);

    void queue(int fd, const std::string &message);
    void numeric(int fd, const std::string &code,
                 const std::string &message);
    void broadcast(const Channel &channel, int exceptFd,
                   const std::string &message);
    std::set<int> channelPeers(int fd) const;
    void leaveAllChannels(int fd, const std::string &reason);
    void quitClient(int fd, const std::string &reason);
    void removeClient(int fd, const std::string &reason);
    void removeFromChannel(int fd, const std::string &channelName,
                           const std::string &reason, bool announce);
    bool hasClient(int fd) const;
    bool validChannelName(const std::string &name) const;
    bool validNickname(const std::string &nickname) const;
    bool isOperator(const Channel &channel, int fd) const;
    int findNickname(const std::string &nickname) const;
    int findUser(const std::string &nickname) const;
    std::string prefix(const Client &client) const;
    static std::string foldCase(const std::string &value);
    static std::string upper(const std::string &value);
    static std::vector<std::string> splitList(const std::string &value);
    static std::vector<std::string> splitParams(const std::string &line);
};

#endif
