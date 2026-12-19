#ifndef SERVER_HPP
#define SERVER_HPP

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

class Server {
public:
    Server(unsigned short port, const std::string &password);
    ~Server();

    bool start();
    void run();
    void stop();

private:
    typedef std::vector<std::string> Params;
    typedef void (Server::*CommandHandler)(Client &, const Params &);

    Server(const Server &);
    Server &operator=(const Server &);

    int _listenFd;
    unsigned short _port;
    std::string _password;
    std::string _creationDate;
    bool _running;
    bool _acceptPaused;
    std::map<int, Client> _clients;
    std::map<std::string, Channel> _channels;
    std::map<std::string, CommandHandler> _commands;

    // server/Server.cpp
    bool setupSocket();
    void registerCommands();

    // server/ServerLoop.cpp
    std::vector<struct pollfd> buildPollFds() const;
    void acceptClient();
    void handleReadable(int fd);
    void handleWritable(int fd);
    void removeClosedClients();
    void processInput(int fd);
    void executeLine(Client &client, const std::string &line);

    // server/ServerClients.cpp
    Client *getClient(int fd);
    Client *findNickname(const std::string &nickname);
    Client *findUser(const std::string &nickname);
    Channel *findChannel(const std::string &name);
    std::set<int> channelPeers(const Client &client) const;
    void leaveChannel(Client &client, const std::string &channelName,
                      const std::string &reason, bool announce);
    void leaveAllChannels(Client &client, const std::string &reason);
    void quitClient(Client &client, const std::string &reason);
    void removeClient(int fd, const std::string &reason);

    // server/ServerReplies.cpp
    void sendTo(int fd, const std::string &message);
    void numeric(Client &client, const std::string &code,
                 const std::string &text);
    void broadcast(const Channel &channel, const std::string &message,
                   int exceptFd = -1);
    void sendWelcome(Client &client);
    void sendNames(Client &client, const Channel &channel);
    void sendWhoReply(Client &client, const std::string &channelName,
                      const Client &target, bool isOperator);
    void errNeedMoreParams(Client &client, const std::string &command);
    void errNoSuchChannel(Client &client, const std::string &name);
    void errNoSuchNick(Client &client, const std::string &nickname);
    void errNotOnChannel(Client &client, const std::string &name);
    void errChanOpNeeded(Client &client, const std::string &name);

    // commands/*.cpp
    void cmdPass(Client &client, const Params &params);
    void cmdNick(Client &client, const Params &params);
    void cmdUser(Client &client, const Params &params);
    void completeRegistration(Client &client);
    void cmdCap(Client &client, const Params &params);
    void cmdPing(Client &client, const Params &params);
    void cmdQuit(Client &client, const Params &params);
    void cmdJoin(Client &client, const Params &params);
    void joinChannel(Client &client, const std::string &name,
                     const std::string &key);
    void cmdPart(Client &client, const Params &params);
    void cmdPrivmsg(Client &client, const Params &params);
    void cmdNotice(Client &client, const Params &params);
    void deliverMessage(Client &client, const Params &params, bool notice);
    void deliverTo(Client &client, const std::string &target,
                   const std::string &text, bool notice);
    void cmdKick(Client &client, const Params &params);
    void cmdInvite(Client &client, const Params &params);
    void cmdTopic(Client &client, const Params &params);
    void cmdMode(Client &client, const Params &params);
    void userMode(Client &client, const Params &params);
    bool parseModeChanges(Client &client, const Channel &channel,
                          const Params &params,
                          std::vector<ModeChange> &changes);
    void applyModeChange(Channel &channel, const ModeChange &change);
    void cmdWho(Client &client, const Params &params);
    void cmdNames(Client &client, const Params &params);
};

#endif
