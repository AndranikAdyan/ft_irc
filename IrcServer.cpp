#include "IrcServer.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <limits>
#include <set>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

static const std::size_t MAX_LINE_CONTENT = 510;
static const std::size_t MAX_OUTPUT = 65536;
extern volatile sig_atomic_t g_stop;

IrcServer::IrcServer(unsigned short port, const std::string &password)
    : _listenFd(-1), _port(port), _password(password), _creationDate(),
      _running(false), _acceptPaused(false) {
    std::time_t now = std::time(0);
    const char *date = std::ctime(&now);
    if (date != 0)
        _creationDate = date;
    if (!_creationDate.empty() && _creationDate[_creationDate.size() - 1] == '\n')
        _creationDate.erase(_creationDate.size() - 1);
}

IrcServer::~IrcServer() {
    stop();
}

bool IrcServer::setupSocket() {
    _listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_listenFd < 0) {
        std::cerr << "[ERROR] socket: " << std::strerror(errno) << std::endl;
        return false;
    }
    int reuse = 1;
    if (setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        std::cerr << "[ERROR] setsockopt: " << std::strerror(errno) << std::endl;
        return false;
    }
    if (fcntl(_listenFd, F_SETFL, O_NONBLOCK) < 0) {
        std::cerr << "[ERROR] fcntl(O_NONBLOCK): " << std::strerror(errno) << std::endl;
        return false;
    }
    struct sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(_port);
    if (bind(_listenFd, reinterpret_cast<struct sockaddr *>(&address), sizeof(address)) < 0) {
        std::cerr << "[ERROR] bind on port " << _port << ": "
                  << std::strerror(errno) << std::endl;
        return false;
    }
    if (listen(_listenFd, 64) < 0) {
        std::cerr << "[ERROR] listen: " << std::strerror(errno) << std::endl;
        return false;
    }
    return true;
}

bool IrcServer::start() {
    if (!setupSocket()) {
        if (_listenFd >= 0)
            close(_listenFd);
        _listenFd = -1;
        return false;
    }
    _running = true;
    std::cerr << "[INFO] Listening on 0.0.0.0:" << _port << std::endl;
    return true;
}

void IrcServer::stop() {
    if (!_running && _listenFd < 0)
        return;
    std::map<int, Client>::iterator it = _clients.begin();
    while (it != _clients.end()) {
        close(it->first);
        ++it;
    }
    _clients.clear();
    if (_listenFd >= 0)
        close(_listenFd);
    _listenFd = -1;
    _running = false;
}

void IrcServer::run() {
    while (_running) {
        if (g_stop)
            break;
        std::vector<struct pollfd> events;
        events.reserve(_clients.size() + 1);
        struct pollfd listener;
        listener.fd = _listenFd;
        listener.events = _acceptPaused ? 0 : POLLIN;
        listener.revents = 0;
        events.push_back(listener);
        std::map<int, Client>::const_iterator it = _clients.begin();
        while (it != _clients.end()) {
            struct pollfd event;
            event.fd = it->first;
            event.events = it->second.quitting ? 0 : POLLIN;
            if (!it->second.output.empty() && it->second.outputOffset < it->second.output.size())
                event.events |= POLLOUT;
            event.revents = 0;
            events.push_back(event);
            ++it;
        }
        int ready = poll(&events[0], events.size(), -1);
        if (ready < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (events[0].revents & POLLIN)
            acceptClient();
        for (std::size_t i = 1; i < events.size(); ++i) {
            int fd = events[i].fd;
            if (!hasClient(fd))
                continue;
            short flags = events[i].revents;
            if (flags & (POLLERR | POLLHUP | POLLNVAL)) {
                removeClient(fd, "connection closed");
                continue;
            }
            if ((flags & POLLIN) && hasClient(fd))
                handleReadable(fd);
            if ((flags & POLLOUT) && hasClient(fd))
                handleWritable(fd);
        }
        std::map<int, Client>::iterator closing = _clients.begin();
        while (closing != _clients.end()) {
            int fd = closing->first;
            if (closing->second.closeRequested) {
                ++closing;
                removeClient(fd, "output buffer exceeded limit");
            } else if (closing->second.quitting && closing->second.output.empty()) {
                ++closing;
                removeClient(fd, "Client Quit");
            } else {
                ++closing;
            }
        }
    }
    stop();
}

void IrcServer::acceptClient() {
    struct sockaddr_in address;
    socklen_t length = sizeof(address);
    int fd = accept(_listenFd, reinterpret_cast<struct sockaddr *>(&address), &length);
    if (fd < 0) {
        if (errno == EMFILE || errno == ENFILE)
            _acceptPaused = true;
        return;
    }
    if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0) {
        close(fd);
        return;
    }
    _clients.insert(std::make_pair(fd, Client(fd)));
}

void IrcServer::handleReadable(int fd) {
    char buffer[4096];
    int received = recv(fd, buffer, sizeof(buffer), 0);
    if (received <= 0) {
        removeClient(fd, "connection closed");
        return;
    }
    Client &client = _clients.find(fd)->second;
    client.appendData(buffer, static_cast<std::size_t>(received));
    processInput(client);
    if (hasClient(fd) && _clients.find(fd)->second.bufferSize() > 65536)
        _clients.find(fd)->second.discardIncompleteCommand();
}

void IrcServer::handleWritable(int fd) {
    Client &client = _clients.find(fd)->second;
    if (client.outputOffset >= client.output.size()) {
        client.output.clear();
        client.outputOffset = 0;
        return;
    }
    std::size_t remaining = client.output.size() - client.outputOffset;
    int sent = send(fd, client.output.data() + client.outputOffset, remaining, 0);
    if (sent <= 0) {
        removeClient(fd, "connection closed");
        return;
    }
    client.outputOffset += static_cast<std::size_t>(sent);
    if (client.outputOffset == client.output.size()) {
        client.output.clear();
        client.outputOffset = 0;
    }
}

void IrcServer::processInput(Client &client) {
    int clientFd = client.fd;
    std::vector<std::string> commands = client.extractCommands();
    for (std::size_t i = 0; i < commands.size(); ++i) {
        if (commands[i].size() > MAX_LINE_CONTENT)
            continue;
        processLine(clientFd, commands[i]);
        if (!hasClient(clientFd) || _clients.find(clientFd)->second.quitting)
            return;
    }
}

std::vector<std::string> IrcServer::splitParams(const std::string &line) {
    std::vector<std::string> params;
    std::size_t pos = 0;
    if (!line.empty() && line[0] == ':') {
        pos = line.find(' ');
        if (pos == std::string::npos)
            return params;
    }
    while (pos < line.size()) {
        while (pos < line.size() && line[pos] == ' ')
            ++pos;
        if (pos >= line.size())
            break;
        if (line[pos] == ':' && !params.empty()) {
            params.push_back(line.substr(pos + 1));
            break;
        }
        std::size_t space = line.find(' ', pos);
        if (space == std::string::npos)
            space = line.size();
        params.push_back(line.substr(pos, space - pos));
        pos = space;
    }
    return params;
}

void IrcServer::processLine(int fd, const std::string &line) {
    if (line.find('\0') != std::string::npos)
        return;
    std::vector<std::string> params = splitParams(line);
    if (params.empty())
        return;
    std::string command = upper(params[0]);
    params.erase(params.begin());
    handleCommand(fd, command, params);
}

void IrcServer::handleCommand(int fd, const std::string &command,
                              const std::vector<std::string> &params) {
    if (command == "PASS" || command == "NICK" || command == "USER") {
        handleRegistration(fd, command, params);
        return;
    }
    if (command == "CAP") {
        if (!params.empty() && upper(params[0]) == "LS")
            queue(fd, ":ircserv CAP * LS :\r\n");
        return;
    }
    Client &client = _clients.find(fd)->second;
    if (!client.registered) {
        numeric(fd, "451", "You have not registered");
        return;
    }
    if (command == "PING") {
        if (params.empty()) {
            numeric(fd, "409", ":No origin specified");
            return;
        }
        queue(fd, ":ircserv PONG ircserv :" + params[0] + "\r\n");
    } else if (command == "JOIN") handleJoin(fd, params);
    else if (command == "PART") handlePart(fd, params);
    else if (command == "PRIVMSG") handlePrivmsg(fd, params, false);
    else if (command == "NOTICE") handlePrivmsg(fd, params, true);
    else if (command == "KICK") handleKick(fd, params);
    else if (command == "INVITE") handleInvite(fd, params);
    else if (command == "TOPIC") handleTopic(fd, params);
    else if (command == "MODE") handleMode(fd, params);
    else if (command == "WHO") handleWho(fd, params);
    else if (command == "NAMES") handleNames(fd, params);
    else if (command == "QUIT") quitClient(fd, params.empty() ? "Client Quit" : params[0]);
    else numeric(fd, "421", command + " :Unknown command");
}

void IrcServer::handleRegistration(int fd, const std::string &command,
                                   const std::vector<std::string> &params) {
    Client &client = _clients.find(fd)->second;
    if (command == "PASS") {
        if (client.registered) { numeric(fd, "462", ":You may not reregister"); return; }
        if (params.empty()) { numeric(fd, "461", "PASS :Not enough parameters"); return; }
        if (params[0] != _password) { client.passwordAccepted = false; numeric(fd, "464", ":Password incorrect"); }
        else client.passwordAccepted = true;
    } else if (command == "NICK") {
        if (params.empty()) { numeric(fd, "431", ":No nickname given"); return; }
        if (!validNickname(params[0])) { numeric(fd, "432", params[0] + " :Erroneous nickname"); return; }
        int existing = findNickname(params[0]);
        if (existing >= 0 && existing != fd) { numeric(fd, "433", params[0] + " :Nickname is already in use"); return; }
        if (client.registered) {
            std::string oldPrefix = prefix(client);
            std::string oldNick = client.nickname;
            client.nickname = params[0];
            if (oldNick != params[0]) {
                std::set<int> recipients = channelPeers(fd);
                recipients.insert(fd);
                std::string msg = ":" + oldPrefix + " NICK :" + params[0] + "\r\n";
                std::set<int>::const_iterator recipient = recipients.begin();
                while (recipient != recipients.end()) {
                    queue(*recipient, msg);
                    ++recipient;
                }
            }
        } else {
            client.nickname = params[0];
        }
    } else {
        if (client.registered) { numeric(fd, "462", ":You may not reregister"); return; }
        if (params.size() < 4 || params[0].empty()) { numeric(fd, "461", "USER :Not enough parameters"); return; }
        client.username = params[0];
        client.realname = params[3];
    }
    if (client.passwordAccepted && !client.nickname.empty() && !client.username.empty() && !client.registered) {
        client.registered = true;
        queue(fd, ":ircserv 001 " + client.nickname + " :Welcome to the IRC server!\r\n");
        queue(fd, ":ircserv 002 " + client.nickname + " :Your host is ircserv\r\n");
        queue(fd, ":ircserv 003 " + client.nickname + " :This server was created " + _creationDate + "\r\n");
        queue(fd, ":ircserv 004 " + client.nickname + " ircserv 1.0 o itklo\r\n");
        queue(fd, ":ircserv 422 " + client.nickname + " :MOTD File is missing\r\n");
        std::cerr << "[INFO] Client " << fd << " successfully registered as "
                  << client.username << std::endl;
    }
}

void IrcServer::handleJoin(int fd, const std::vector<std::string> &params) {
    if (params.empty()) {
        numeric(fd, "461", "JOIN :Not enough parameters");
        return;
    }
    if (params[0] == "0") {
        std::set<std::string> channels = _clients.find(fd)->second.channels;
        std::set<std::string>::const_iterator it = channels.begin();
        while (it != channels.end()) {
            removeFromChannel(fd, *it, _clients.find(fd)->second.nickname, true);
            ++it;
        }
        return;
    }
    std::vector<std::string> names = splitList(params[0]);
    std::vector<std::string> keys;
    if (params.size() > 1)
        keys = splitList(params[1]);
    for (std::size_t i = 0; i < names.size(); ++i)
        joinChannel(fd, names[i], i < keys.size() ? keys[i] : "");
}

void IrcServer::joinChannel(int fd, const std::string &name, const std::string &password) {
    if (!validChannelName(name)) { numeric(fd, "403", name + " :No such channel"); return; }
    Client &client = _clients.find(fd)->second;
    std::string key = foldCase(name);
    Channel &channel = _channels.insert(std::make_pair(key, Channel(name))).first->second;
    if (channel.members.find(fd) != channel.members.end()) return;
    if (channel.inviteOnly && channel.invited.find(fd) == channel.invited.end()) { numeric(fd, "473", channel.name + " :Cannot join channel (+i)"); return; }
    if (channel.hasKey && password != channel.key) { numeric(fd, "475", channel.name + " :Cannot join channel (+k)"); return; }
    if (channel.hasLimit && channel.members.size() >= channel.limit) { numeric(fd, "471", channel.name + " :Cannot join channel (+l)"); return; }
    bool first = channel.members.empty();
    channel.members.insert(fd);
    if (first) channel.operators.insert(fd);
    channel.invited.erase(fd);
    client.channels.insert(key);
    std::cerr << "[INFO] User " << client.username << " added to " << channel.name << std::endl;
    std::string message = ":" + prefix(client) + " JOIN " + channel.name + "\r\n";
    broadcast(channel, -1, message);
    if (!channel.topic.empty()) numeric(fd, "332", channel.name + " :" + channel.topic);
    sendNames(fd, channel);
}

void IrcServer::sendNames(int fd, const Channel &channel) {
    std::string memberNames;
    std::set<int>::const_iterator member = channel.members.begin();
    while (member != channel.members.end()) {
        std::map<int, Client>::const_iterator memberClient = _clients.find(*member);
        if (memberClient != _clients.end()) {
            if (!memberNames.empty())
                memberNames += " ";
            if (channel.operators.find(*member) != channel.operators.end())
                memberNames += "@";
            memberNames += memberClient->second.nickname;
        }
        ++member;
    }
    numeric(fd, "353", "= " + channel.name + " :" + memberNames);
    numeric(fd, "366", channel.name + " :End of /NAMES list");
}

void IrcServer::handleNames(int fd, const std::vector<std::string> &params) {
    if (params.empty()) {
        numeric(fd, "366", "* :End of /NAMES list");
        return;
    }
    std::vector<std::string> names = splitList(params[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        std::map<std::string, Channel>::const_iterator it = _channels.find(foldCase(names[i]));
        if (it == _channels.end())
            numeric(fd, "366", names[i] + " :End of /NAMES list");
        else
            sendNames(fd, it->second);
    }
}

void IrcServer::sendWhoReply(int fd, const std::string &channelName, const Client &target, bool isOp) {
    numeric(fd, "352", channelName + " " + target.username + " localhost ircserv " +
            target.nickname + " H" + (isOp ? "@" : "") + " :0 " + target.realname);
}

void IrcServer::handleWho(int fd, const std::vector<std::string> &params) {
    std::string mask = params.empty() ? "*" : params[0];
    std::map<std::string, Channel>::const_iterator channel = _channels.find(foldCase(mask));
    if (channel != _channels.end()) {
        std::set<int>::const_iterator member = channel->second.members.begin();
        while (member != channel->second.members.end()) {
            std::map<int, Client>::const_iterator client = _clients.find(*member);
            if (client != _clients.end())
                sendWhoReply(fd, channel->second.name, client->second, isOperator(channel->second, *member));
            ++member;
        }
    } else {
        int target = findUser(mask);
        if (target >= 0)
            sendWhoReply(fd, "*", _clients.find(target)->second, false);
    }
    numeric(fd, "315", mask + " :End of /WHO list");
}


void IrcServer::handlePart(int fd, const std::vector<std::string> &params) {
    if (params.empty()) { numeric(fd, "461", "PART :Not enough parameters"); return; }
    std::string reason = params.size() > 1 ? params[1] : _clients.find(fd)->second.nickname;
    std::vector<std::string> names = splitList(params[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        std::string key = foldCase(names[i]);
        std::map<std::string, Channel>::const_iterator channel = _channels.find(key);
        if (channel == _channels.end()) {
            numeric(fd, "403", names[i] + " :No such channel");
            continue;
        }
        if (channel->second.members.find(fd) == channel->second.members.end()) {
            numeric(fd, "442", names[i] + " :You're not on that channel");
            continue;
        }
        removeFromChannel(fd, key, reason, true);
    }
}

void IrcServer::handlePrivmsg(int fd, const std::vector<std::string> &params, bool notice) {
    if (params.empty() || params[0].empty()) {
        if (!notice)
            numeric(fd, "411", ":No recipient given");
        return;
    }
    if (params.size() < 2 || params[1].empty()) {
        if (!notice)
            numeric(fd, "412", ":No text to send");
        return;
    }
    std::vector<std::string> targets = splitList(params[0]);
    for (std::size_t i = 0; i < targets.size(); ++i)
        sendMessage(fd, targets[i], params[1], notice);
}

void IrcServer::sendMessage(int fd, const std::string &target, const std::string &text, bool notice) {
    Client &client = _clients.find(fd)->second;
    std::string command = notice ? "NOTICE" : "PRIVMSG";
    if (target[0] == '#') {
        std::map<std::string, Channel>::iterator it = _channels.find(foldCase(target));
        if (it == _channels.end()) {
            if (!notice)
                numeric(fd, "403", target + " :No such channel");
            return;
        }
        if (it->second.members.find(fd) == it->second.members.end()) {
            if (!notice)
                numeric(fd, "404", target + " :Cannot send to channel");
            return;
        }
        broadcast(it->second, fd, ":" + prefix(client) + " " + command + " " +
                  it->second.name + " :" + text + "\r\n");
        return;
    }
    int recipient = findUser(target);
    if (recipient < 0) {
        if (!notice)
            numeric(fd, "401", target + " :No such nick/channel");
        return;
    }
    queue(recipient, ":" + prefix(client) + " " + command + " " +
          _clients.find(recipient)->second.nickname + " :" + text + "\r\n");
}

void IrcServer::handleKick(int fd, const std::vector<std::string> &params) {
    if (params.size() < 2) { numeric(fd, "461", "KICK :Not enough parameters"); return; }
    std::string reason = params.size() > 2 && !params[2].empty() ? params[2] : params[1];
    std::string key = foldCase(params[0]);
    std::map<std::string, Channel>::iterator it = _channels.find(key);
    if (it == _channels.end()) { numeric(fd, "403", params[0] + " :No such channel"); return; }
    if (it->second.members.find(fd) == it->second.members.end()) {
        numeric(fd, "442", params[0] + " :You're not on that channel");
        return;
    }
    if (!isOperator(it->second, fd)) { numeric(fd, "482", params[0] + " :You're not channel operator"); return; }
    int target = findUser(params[1]);
    if (target < 0 || it->second.members.find(target) == it->second.members.end()) { numeric(fd, "441", params[1] + " " + params[0] + " :They aren't on that channel"); return; }
    Client &client = _clients.find(fd)->second;
    std::string message = ":" + prefix(client) + " KICK " + it->second.name + " " + params[1] + " :" + reason + "\r\n";
    broadcast(it->second, -1, message);
    removeFromChannel(target, key, reason, false);
}

void IrcServer::handleInvite(int fd, const std::vector<std::string> &params) {
    if (params.size() < 2) { numeric(fd, "461", "INVITE :Not enough parameters"); return; }
    std::map<std::string, Channel>::iterator it = _channels.find(foldCase(params[1]));
    int target = findUser(params[0]);
    if (target < 0) { numeric(fd, "401", params[0] + " :No such nick"); return; }
    if (it == _channels.end()) { numeric(fd, "403", params[1] + " :No such channel"); return; }
    if (it->second.members.find(fd) == it->second.members.end()) { numeric(fd, "442", it->second.name + " :You're not on that channel"); return; }
    if (it->second.inviteOnly && !isOperator(it->second, fd)) { numeric(fd, "482", it->second.name + " :You're not channel operator"); return; }
    if (it->second.members.find(target) != it->second.members.end()) { numeric(fd, "443", params[0] + " " + params[1] + " :User is already on channel"); return; }
    it->second.invited.insert(target);
    const std::string &targetNick = _clients.find(target)->second.nickname;
    queue(target, ":" + prefix(_clients.find(fd)->second) + " INVITE " + targetNick + " " + it->second.name + "\r\n");
    queue(fd, ":ircserv 341 " + _clients.find(fd)->second.nickname + " " + targetNick + " " + it->second.name + "\r\n");
}

void IrcServer::handleTopic(int fd, const std::vector<std::string> &params) {
    if (params.empty()) { numeric(fd, "461", "TOPIC :Not enough parameters"); return; }
    std::map<std::string, Channel>::iterator it = _channels.find(foldCase(params[0]));
    if (it == _channels.end()) { numeric(fd, "403", params[0] + " :No such channel"); return; }
    if (it->second.members.find(fd) == it->second.members.end()) { numeric(fd, "442", it->second.name + " :You're not on that channel"); return; }
    if (params.size() < 2) {
        if (it->second.topic.empty()) numeric(fd, "331", it->second.name + " :No topic is set");
        else numeric(fd, "332", it->second.name + " :" + it->second.topic);
        return;
    }
    if (it->second.topicOperatorsOnly && !isOperator(it->second, fd)) { numeric(fd, "482", it->second.name + " :You're not channel operator"); return; }
    it->second.topic = params[1];
    broadcast(it->second, -1, ":" + prefix(_clients.find(fd)->second) + " TOPIC " + it->second.name + " :" + params[1] + "\r\n");
}

void IrcServer::handleMode(int fd, const std::vector<std::string> &params) {
    if (params.empty()) { numeric(fd, "461", "MODE :Not enough parameters"); return; }
    if (params[0][0] != '#') {
        handleUserMode(fd, params);
        return;
    }
    std::map<std::string, Channel>::iterator it = _channels.find(foldCase(params[0]));
    if (it == _channels.end()) { numeric(fd, "403", params[0] + " :No such channel"); return; }
    if (params.size() == 1) {
        std::string modes = "+";
        if (it->second.inviteOnly) modes += "i";
        if (it->second.topicOperatorsOnly) modes += "t";
        if (it->second.hasKey) modes += "k";
        if (it->second.hasLimit) modes += "l";
        numeric(fd, "324", params[0] + " :" + modes);
        return;
    }
    if (params.size() == 2 && (params[1] == "b" || params[1] == "+b")) {
        numeric(fd, "368", it->second.name + " :End of channel ban list");
        return;
    }
    if (!isOperator(it->second, fd)) { numeric(fd, "482", params[0] + " :You're not channel operator"); return; }
    bool adding = true;
    std::size_t arg = 2;
    std::string mode = params[1];

        bool checkingAdding = true;
        std::size_t checkingArg = 2;
        for (std::size_t i = 0; i < mode.size(); ++i) {
            char flag = mode[i];
            if (flag == '+') { checkingAdding = true; continue; }
            if (flag == '-') { checkingAdding = false; continue; }
            if (flag != 'i' && flag != 't' && flag != 'k' && flag != 'l' && flag != 'o') {
                numeric(fd, "472", std::string(1, flag) + " :is unknown mode char to me");
                return;
            }
            if (((flag == 'k' || flag == 'l') && checkingAdding) || flag == 'o') {
                if (checkingArg >= params.size()) {
                    numeric(fd, "461", "MODE :Not enough parameters");
                    return;
                }
                if (flag == 'l' && (params[checkingArg].empty() || params[checkingArg] == "0")) {
                    numeric(fd, "461", "MODE :Invalid user limit");
                    return;
                }
                if (flag == 'l') {
                    for (std::size_t digit = 0; digit < params[checkingArg].size(); ++digit) {
                        if (params[checkingArg][digit] < '0' || params[checkingArg][digit] > '9') {
                            numeric(fd, "461", "MODE :Invalid user limit");
                            return;
                        }
                    }
                    unsigned long limit = std::strtoul(params[checkingArg].c_str(), 0, 10);
                    if (limit > static_cast<unsigned long>(std::numeric_limits<std::size_t>::max())) {
                        numeric(fd, "461", "MODE :Invalid user limit");
                        return;
                    }
                }
                if (flag == 'o') {
                    int target = findUser(params[checkingArg]);
                    if (target < 0) {
                        numeric(fd, "401", params[checkingArg] + " :No such nick");
                        return;
                    }
                    if (it->second.members.find(target) == it->second.members.end()) {
                        numeric(fd, "441", params[checkingArg] + " " + params[0] + " :They aren't on that channel");
                        return;
                    }
                }
                ++checkingArg;
            }
        }

    for (std::size_t i = 0; i < mode.size(); ++i) {
        char flag = mode[i];
        if (flag == '+') { adding = true; continue; }
        if (flag == '-') { adding = false; continue; }
        if (flag == 'i') it->second.inviteOnly = adding;
        else if (flag == 't') it->second.topicOperatorsOnly = adding;
        else if (flag == 'k' && adding && arg < params.size()) { it->second.hasKey = true; it->second.key = params[arg++]; }
        else if (flag == 'k' && adding) { numeric(fd, "461", "MODE :Not enough parameters"); return; }
        else if (flag == 'k' && !adding) { it->second.hasKey = false; it->second.key.clear(); }
        else if (flag == 'l' && adding && arg < params.size()) { it->second.hasLimit = true; it->second.limit = static_cast<std::size_t>(std::strtoul(params[arg++].c_str(), 0, 10)); }
        else if (flag == 'l' && adding) { numeric(fd, "461", "MODE :Not enough parameters"); return; }
        else if (flag == 'l' && !adding) it->second.hasLimit = false;
        else if (flag == 'o' && arg < params.size()) {
            std::string nickname = params[arg++];
            int target = findUser(nickname);
            if (target < 0) { numeric(fd, "401", nickname + " :No such nick"); return; }
            if (it->second.members.find(target) == it->second.members.end()) { numeric(fd, "441", nickname + " " + params[0] + " :They aren't on that channel"); return; }
            if (adding) it->second.operators.insert(target);
            else it->second.operators.erase(target);
        }
        else if (flag == 'o') { numeric(fd, "461", "MODE :Not enough parameters"); return; }
        else { numeric(fd, "472", std::string(1, flag) + " :is unknown mode char to me"); return; }
    }
    std::string modeMessage = ":" + prefix(_clients.find(fd)->second) + " MODE " + it->second.name + " " + params[1];
    for (std::size_t i = 2; i < params.size(); ++i)
        modeMessage += " " + params[i];
    broadcast(it->second, -1, modeMessage + "\r\n");
}

void IrcServer::handleUserMode(int fd, const std::vector<std::string> &params) {
    int target = findUser(params[0]);
    if (target < 0) {
        numeric(fd, "401", params[0] + " :No such nick/channel");
        return;
    }
    if (target != fd) {
        numeric(fd, "502", ":Cannot change mode for other users");
        return;
    }
    if (params.size() == 1)
        numeric(fd, "221", "+");
}

void IrcServer::queue(int fd, const std::string &message) {
    if (!hasClient(fd))
        return;
    Client &client = _clients.find(fd)->second;
    if (message.size() > MAX_OUTPUT || client.output.size() > MAX_OUTPUT - message.size()) {
        client.closeRequested = true;
        return;
    }
    client.output.append(message);
}

void IrcServer::numeric(int fd, const std::string &code, const std::string &message) {
    std::string nick = hasClient(fd) && !_clients.find(fd)->second.nickname.empty() ? _clients.find(fd)->second.nickname : "*";
    std::string formatted = message;
    if (!formatted.empty() && formatted[0] != ':' && formatted.find(" :") == std::string::npos)
        formatted = ":" + formatted;
    queue(fd, ":ircserv " + code + " " + nick + " " + formatted + "\r\n");
}

void IrcServer::broadcast(const Channel &channel, int exceptFd, const std::string &message) {
    std::set<int>::const_iterator it = channel.members.begin();
    while (it != channel.members.end()) {
        if (*it != exceptFd) queue(*it, message);
        ++it;
    }
}

std::set<int> IrcServer::channelPeers(int fd) const {
    std::set<int> peers;
    std::map<int, Client>::const_iterator client = _clients.find(fd);
    if (client == _clients.end())
        return peers;
    std::set<std::string>::const_iterator name = client->second.channels.begin();
    while (name != client->second.channels.end()) {
        std::map<std::string, Channel>::const_iterator channel = _channels.find(*name);
        if (channel != _channels.end())
            peers.insert(channel->second.members.begin(), channel->second.members.end());
        ++name;
    }
    peers.erase(fd);
    return peers;
}

void IrcServer::leaveAllChannels(int fd, const std::string &reason) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it == _clients.end())
        return;
    std::string quitMessage = ":" + prefix(it->second) + " QUIT :" + reason + "\r\n";
    std::set<int> peers = channelPeers(fd);
    std::set<int>::const_iterator peer = peers.begin();
    while (peer != peers.end()) {
        queue(*peer, quitMessage);
        ++peer;
    }
    std::vector<std::string> names(it->second.channels.begin(), it->second.channels.end());
    for (std::size_t i = 0; i < names.size(); ++i)
        removeFromChannel(fd, names[i], reason, false);
    std::map<std::string, Channel>::iterator channel = _channels.begin();
    while (channel != _channels.end()) {
        channel->second.invited.erase(fd);
        ++channel;
    }
}

void IrcServer::quitClient(int fd, const std::string &reason) {
    Client &client = _clients.find(fd)->second;
    leaveAllChannels(fd, reason);
    queue(fd, "ERROR :Closing Link: " + (client.nickname.empty() ? std::string("*") : client.nickname) + " (" + reason + ")\r\n");
    client.registered = false;
    client.nickname.clear();
    client.quitting = true;
}

void IrcServer::removeClient(int fd, const std::string &reason) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    if (it == _clients.end())
        return;
    leaveAllChannels(fd, reason);
    close(fd);
    _clients.erase(it);
    _acceptPaused = false;
}

void IrcServer::removeFromChannel(int fd, const std::string &channelName, const std::string &reason, bool announce) {
    std::string key = foldCase(channelName);
    std::map<std::string, Channel>::iterator it = _channels.find(key);
    if (it == _channels.end() || it->second.members.find(fd) == it->second.members.end()) return;
    if (announce && hasClient(fd)) broadcast(it->second, -1, ":" + prefix(_clients.find(fd)->second) + " PART " + it->second.name + " :" + reason + "\r\n");
    it->second.members.erase(fd);
    it->second.operators.erase(fd);
    if (it->second.operators.empty() && !it->second.members.empty()) {
        int promoted = *it->second.members.begin();
        it->second.operators.insert(promoted);
        broadcast(it->second, -1, ":ircserv MODE " + it->second.name + " +o " + _clients.find(promoted)->second.nickname + "\r\n");
    }
    if (hasClient(fd)) _clients.find(fd)->second.channels.erase(key);
    if (it->second.members.empty()) _channels.erase(it);
}

bool IrcServer::hasClient(int fd) const { return _clients.find(fd) != _clients.end(); }
bool IrcServer::validChannelName(const std::string &name) const {
    if (name.size() < 2 || name.size() > 50 || name[0] != '#')
        return false;
    for (std::size_t i = 1; i < name.size(); ++i) {
        unsigned char character = static_cast<unsigned char>(name[i]);
        if (character <= 0x20 || character == ',' || character == 0x07)
            return false;
    }
    return true;
}

bool IrcServer::validNickname(const std::string &nickname) const {
    static const std::string special = "[]\\`_^{|}";
    if (nickname.empty() || nickname.size() > 30)
        return false;
    for (std::size_t i = 0; i < nickname.size(); ++i) {
        char character = nickname[i];
        bool letter = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
        bool digit = character >= '0' && character <= '9';
        bool isSpecial = special.find(character) != std::string::npos;
        if (i == 0 && !letter && !isSpecial)
            return false;
        if (!letter && !digit && !isSpecial && character != '-')
            return false;
    }
    return true;
}

bool IrcServer::isOperator(const Channel &channel, int fd) const { return channel.operators.find(fd) != channel.operators.end(); }

int IrcServer::findNickname(const std::string &nickname) const {
    std::map<int, Client>::const_iterator it = _clients.begin();
    std::string key = foldCase(nickname);
    while (it != _clients.end()) {
        if (foldCase(it->second.nickname) == key)
            return it->first;
        ++it;
    }
    return -1;
}

int IrcServer::findUser(const std::string &nickname) const {
    int fd = findNickname(nickname);
    if (fd < 0 || !_clients.find(fd)->second.registered)
        return -1;
    return fd;
}

std::vector<std::string> IrcServer::splitList(const std::string &value) {
    std::vector<std::string> items;
    std::size_t start = 0;
    while (start <= value.size()) {
        std::size_t comma = value.find(',', start);
        if (comma == std::string::npos)
            comma = value.size();
        if (comma > start)
            items.push_back(value.substr(start, comma - start));
        start = comma + 1;
    }
    return items;
}

std::string IrcServer::foldCase(const std::string &value) {
    std::string result = value;
    for (std::size_t i = 0; i < result.size(); ++i) {
        unsigned char character = static_cast<unsigned char>(result[i]);
        if (character >= 'A' && character <= 'Z')
            result[i] = static_cast<char>(character + ('a' - 'A'));
        else if (character == '[')
            result[i] = '{';
        else if (character == ']')
            result[i] = '}';
        else if (character == '\\')
            result[i] = '|';
        else if (character == '^')
            result[i] = '~';
    }
    return result;
}

std::string IrcServer::prefix(const Client &client) const {
    return client.nickname + "!" + client.username + "@localhost";
}

std::string IrcServer::upper(const std::string &value) {
    std::string result = value;
    for (std::size_t i = 0; i < result.size(); ++i)
        if (result[i] >= 'a' && result[i] <= 'z') result[i] = static_cast<char>(result[i] - 'a' + 'A');
    return result;
}
