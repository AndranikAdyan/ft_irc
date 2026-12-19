#include "Server.hpp"

#include <cerrno>
#include <cstring>
#include <ctime>
#include <iostream>
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

Server::Server(unsigned short port, const std::string &password)
    : _listenFd(-1), _port(port), _password(password), _running(false),
      _acceptPaused(false) {
    std::time_t now = std::time(0);
    const char *date = std::ctime(&now);
    if (date != 0)
        _creationDate = date;
    if (!_creationDate.empty() && _creationDate[_creationDate.size() - 1] == '\n')
        _creationDate.erase(_creationDate.size() - 1);
    registerCommands();
}

Server::~Server() {
    stop();
}

void Server::registerCommands() {
    _commands["PASS"] = &Server::cmdPass;
    _commands["NICK"] = &Server::cmdNick;
    _commands["USER"] = &Server::cmdUser;
    _commands["CAP"] = &Server::cmdCap;
    _commands["PING"] = &Server::cmdPing;
    _commands["QUIT"] = &Server::cmdQuit;
    _commands["JOIN"] = &Server::cmdJoin;
    _commands["PART"] = &Server::cmdPart;
    _commands["PRIVMSG"] = &Server::cmdPrivmsg;
    _commands["NOTICE"] = &Server::cmdNotice;
    _commands["KICK"] = &Server::cmdKick;
    _commands["INVITE"] = &Server::cmdInvite;
    _commands["TOPIC"] = &Server::cmdTopic;
    _commands["MODE"] = &Server::cmdMode;
    _commands["WHO"] = &Server::cmdWho;
    _commands["NAMES"] = &Server::cmdNames;
}

bool Server::setupSocket() {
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
        std::cerr << "[ERROR] bind on port " << _port << ": " << std::strerror(errno) << std::endl;
        return false;
    }
    if (listen(_listenFd, 64) < 0) {
        std::cerr << "[ERROR] listen: " << std::strerror(errno) << std::endl;
        return false;
    }
    return true;
}

bool Server::start() {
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

void Server::stop() {
    if (!_running && _listenFd < 0)
        return;
    std::map<int, Client>::iterator it = _clients.begin();
    while (it != _clients.end()) {
        close(it->first);
        ++it;
    }
    _clients.clear();
    _channels.clear();
    if (_listenFd >= 0)
        close(_listenFd);
    _listenFd = -1;
    _running = false;
}
