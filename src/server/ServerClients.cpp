#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

#include <unistd.h>

Client *Server::getClient(int fd) {
    std::map<int, Client>::iterator it = _clients.find(fd);
    return it == _clients.end() ? 0 : &it->second;
}

// Includes clients that are not registered yet, so a nickname cannot be
// taken twice during registration.
Client *Server::findNickname(const std::string &nickname) {
    std::string key = foldCase(nickname);
    std::map<int, Client>::iterator it = _clients.begin();
    while (it != _clients.end()) {
        if (!it->second.getNickname().empty() && foldCase(it->second.getNickname()) == key)
            return &it->second;
        ++it;
    }
    return 0;
}

Client *Server::findUser(const std::string &nickname) {
    Client *client = findNickname(nickname);
    if (client == 0 || !client->isRegistered())
        return 0;
    return client;
}

Channel *Server::findChannel(const std::string &name) {
    std::map<std::string, Channel>::iterator it = _channels.find(foldCase(name));
    return it == _channels.end() ? 0 : &it->second;
}

std::set<int> Server::channelPeers(const Client &client) const {
    std::set<int> peers;
    const std::set<std::string> &names = client.getChannels();
    std::set<std::string>::const_iterator name = names.begin();
    while (name != names.end()) {
        std::map<std::string, Channel>::const_iterator channel = _channels.find(*name);
        if (channel != _channels.end())
            peers.insert(channel->second.getMembers().begin(), channel->second.getMembers().end());
        ++name;
    }
    peers.erase(client.getFd());
    return peers;
}

void Server::leaveChannel(Client &client, const std::string &channelName,
                          const std::string &reason, bool announce) {
    std::string key = foldCase(channelName);
    std::map<std::string, Channel>::iterator it = _channels.find(key);
    if (it == _channels.end() || !it->second.isMember(client.getFd()))
        return;
    Channel &channel = it->second;
    if (announce)
        broadcast(channel, ":" + client.getPrefix() + " PART " + channel.getName() + " :" + reason + "\r\n");
    int promoted = channel.removeMember(client.getFd());
    client.removeChannel(key);
    if (promoted >= 0) {
        broadcast(channel, ":" SERVER_NAME " MODE " + channel.getName() + " +o " +
                  getClient(promoted)->getNickname() + "\r\n");
    }
    if (channel.isEmpty())
        _channels.erase(it);
}

void Server::leaveAllChannels(Client &client, const std::string &reason) {
    std::string quitMessage = ":" + client.getPrefix() + " QUIT :" + reason + "\r\n";
    std::set<int> peers = channelPeers(client);
    std::set<int>::const_iterator peer = peers.begin();
    while (peer != peers.end()) {
        sendTo(*peer, quitMessage);
        ++peer;
    }
    std::set<std::string> names = client.getChannels();
    std::set<std::string>::const_iterator name = names.begin();
    while (name != names.end()) {
        leaveChannel(client, *name, reason, false);
        ++name;
    }
    std::map<std::string, Channel>::iterator channel = _channels.begin();
    while (channel != _channels.end()) {
        channel->second.uninvite(client.getFd());
        ++channel;
    }
}

// The client is removed from every channel right away, but the socket stays
// open until the ERROR reply has been sent.
void Server::quitClient(Client &client, const std::string &reason) {
    leaveAllChannels(client, reason);
    std::string nickname = client.getNickname().empty() ? "*" : client.getNickname();
    client.queueOutput("ERROR :Closing Link: " + nickname + " (" + reason + ")\r\n");
    client.setRegistered(false);
    client.setNickname("");
    client.markQuitting();
}

void Server::removeClient(int fd, const std::string &reason) {
    Client *client = getClient(fd);
    if (client == 0)
        return;
    leaveAllChannels(*client, reason);
    close(fd);
    _clients.erase(fd);
    _acceptPaused = false;
}

void Server::completeRegistration(Client &client) {
    if (client.isRegistered() || !client.isPasswordAccepted() ||
        client.getNickname().empty() || client.getUsername().empty())
        return;
    client.setRegistered(true);
    sendWelcome(client);
}
