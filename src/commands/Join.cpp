#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

#include <iostream>

void Server::cmdJoin(Client &client, const Params &params) {
    if (params.empty()) {
        errNeedMoreParams(client, "JOIN");
        return;
    }
    if (params[0] == "0") {
        std::set<std::string> names = client.getChannels();
        std::set<std::string>::const_iterator name = names.begin();
        while (name != names.end()) {
            leaveChannel(client, *name, client.getNickname(), true);
            ++name;
        }
        return;
    }
    std::vector<std::string> names = splitList(params[0]);
    std::vector<std::string> keys;
    if (params.size() > 1)
        keys = splitList(params[1]);
    for (std::size_t i = 0; i < names.size(); ++i)
        joinChannel(client, names[i], i < keys.size() ? keys[i] : "");
}

void Server::joinChannel(Client &client, const std::string &name, const std::string &key) {
    if (!isValidChannelName(name)) {
        errNoSuchChannel(client, name);
        return;
    }
    std::string channelKey = foldCase(name);
    Channel &channel = _channels.insert(std::make_pair(channelKey, Channel(name))).first->second;
    int fd = client.getFd();
    if (channel.isMember(fd))
        return;
    if (channel.isInviteOnly() && !channel.isInvited(fd)) {
        numeric(client, ERR_INVITEONLYCHAN, channel.getName() + " :Cannot join channel (+i)");
        return;
    }
    if (channel.hasKey() && key != channel.getKey()) {
        numeric(client, ERR_BADCHANNELKEY, channel.getName() + " :Cannot join channel (+k)");
        return;
    }
    if (channel.isFull()) {
        numeric(client, ERR_CHANNELISFULL, channel.getName() + " :Cannot join channel (+l)");
        return;
    }
    channel.addMember(fd);
    client.addChannel(channelKey);
    std::cerr << "[INFO] " << client.getNickname() << " joined " << channel.getName() << std::endl;
    broadcast(channel, ":" + client.getPrefix() + " JOIN " + channel.getName() + "\r\n");
    if (!channel.getTopic().empty())
        numeric(client, RPL_TOPIC, channel.getName() + " :" + channel.getTopic());
    sendNames(client, channel);
}
