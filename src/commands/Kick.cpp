#include "Server.hpp"
#include "Replies.hpp"

void Server::cmdKick(Client &client, const Params &params) {
    if (params.size() < 2) {
        errNeedMoreParams(client, "KICK");
        return;
    }
    Channel *channel = findChannel(params[0]);
    if (channel == 0) {
        errNoSuchChannel(client, params[0]);
        return;
    }
    if (!channel->isMember(client.getFd())) {
        errNotOnChannel(client, channel->getName());
        return;
    }
    if (!channel->isOperator(client.getFd())) {
        errChanOpNeeded(client, channel->getName());
        return;
    }
    Client *target = findUser(params[1]);
    if (target == 0 || !channel->isMember(target->getFd())) {
        numeric(client, ERR_USERNOTINCHANNEL, params[1] + " " + channel->getName() +
                " :They aren't on that channel");
        return;
    }
    std::string reason = params.size() > 2 && !params[2].empty() ? params[2] : client.getNickname();
    broadcast(*channel, ":" + client.getPrefix() + " KICK " + channel->getName() + " " +
              target->getNickname() + " :" + reason + "\r\n");
    leaveChannel(*target, channel->getName(), reason, false);
}
