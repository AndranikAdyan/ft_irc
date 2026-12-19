#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

extern volatile sig_atomic_t g_stop;

static const std::size_t READ_SIZE = 4096;
static const std::size_t MAX_LINE_CONTENT = 510;
static const std::size_t MAX_INPUT_BUFFER = 65536;

void Server::run() {
    while (_running && !g_stop) {
        std::vector<struct pollfd> fds = buildPollFds();
        if (poll(&fds[0], fds.size(), -1) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (fds[0].revents & POLLIN)
            acceptClient();
        for (std::size_t i = 1; i < fds.size(); ++i) {
            int fd = fds[i].fd;
            short events = fds[i].revents;
            if (getClient(fd) == 0)
                continue;
            if (events & (POLLERR | POLLHUP | POLLNVAL)) {
                removeClient(fd, "Connection closed");
                continue;
            }
            if ((events & POLLIN) && getClient(fd) != 0)
                handleReadable(fd);
            if ((events & POLLOUT) && getClient(fd) != 0)
                handleWritable(fd);
        }
        removeClosedClients();
    }
    stop();
}

std::vector<struct pollfd> Server::buildPollFds() const {
    std::vector<struct pollfd> fds;
    fds.reserve(_clients.size() + 1);
    struct pollfd listener;
    listener.fd = _listenFd;
    listener.events = _acceptPaused ? 0 : POLLIN;
    listener.revents = 0;
    fds.push_back(listener);
    std::map<int, Client>::const_iterator it = _clients.begin();
    while (it != _clients.end()) {
        struct pollfd entry;
        entry.fd = it->first;
        entry.events = it->second.isQuitting() ? 0 : POLLIN;
        if (it->second.hasOutput())
            entry.events |= POLLOUT;
        entry.revents = 0;
        fds.push_back(entry);
        ++it;
    }
    return fds;
}

void Server::acceptClient() {
    struct sockaddr_in address;
    socklen_t length = sizeof(address);
    int fd = accept(_listenFd, reinterpret_cast<struct sockaddr *>(&address), &length);
    if (fd < 0) {
        // Out of descriptors: stop polling the listener until a client leaves,
        // otherwise poll() would report it as readable forever.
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

void Server::handleReadable(int fd) {
    char buffer[READ_SIZE];
    ssize_t received = recv(fd, buffer, sizeof(buffer), 0);
    if (received <= 0) {
        removeClient(fd, "Connection closed");
        return;
    }
    getClient(fd)->appendInput(buffer, static_cast<std::size_t>(received));
    processInput(fd);
    Client *client = getClient(fd);
    if (client != 0 && client->inputSize() > MAX_INPUT_BUFFER)
        client->clearInput();
}

void Server::handleWritable(int fd) {
    Client *client = getClient(fd);
    ssize_t sent = send(fd, client->outputData(), client->outputSize(), 0);
    if (sent <= 0) {
        removeClient(fd, "Connection closed");
        return;
    }
    client->consumeOutput(static_cast<std::size_t>(sent));
}

void Server::removeClosedClients() {
    std::map<int, Client>::iterator it = _clients.begin();
    while (it != _clients.end()) {
        int fd = it->first;
        bool overflow = it->second.isCloseRequested();
        bool quitDone = it->second.isQuitting() && !it->second.hasOutput();
        ++it;
        if (overflow)
            removeClient(fd, "Output buffer exceeded limit");
        else if (quitDone)
            removeClient(fd, "Client Quit");
    }
}

void Server::processInput(int fd) {
    std::vector<std::string> lines = getClient(fd)->extractCommands();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (lines[i].size() > MAX_LINE_CONTENT || lines[i].find('\0') != std::string::npos)
            continue;
        executeLine(*getClient(fd), lines[i]);
        Client *client = getClient(fd);
        if (client == 0 || client->isQuitting())
            return;
    }
}

void Server::executeLine(Client &client, const std::string &line) {
    Params params = splitParams(line);
    if (params.empty())
        return;
    std::string command = toUpper(params[0]);
    params.erase(params.begin());
    std::map<std::string, CommandHandler>::const_iterator handler = _commands.find(command);
    bool allowedBeforeRegistration = command == "PASS" || command == "NICK" ||
                                     command == "USER" || command == "CAP" ||
                                     command == "QUIT";
    if (!client.isRegistered() && !allowedBeforeRegistration) {
        numeric(client, ERR_NOTREGISTERED, ":You have not registered");
        return;
    }
    if (handler == _commands.end()) {
        numeric(client, ERR_UNKNOWNCOMMAND, command + " :Unknown command");
        return;
    }
    (this->*(handler->second))(client, params);
}
