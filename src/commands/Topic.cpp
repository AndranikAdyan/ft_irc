#include "Server.hpp"
#include "Replies.hpp"

void Server::cmdTopic(Client &client, const Params &params) {
    if (params.empty()) {
        errNeedMoreParams(client, "TOPIC");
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
    if (params.size() < 2) {
        if (channel->getTopic().empty())
            numeric(client, RPL_NOTOPIC, channel->getName() + " :No topic is set");
        else
            numeric(client, RPL_TOPIC, channel->getName() + " :" + channel->getTopic());
        return;
    }
    if (channel->isTopicRestricted() && !channel->isOperator(client.getFd())) {
        errChanOpNeeded(client, channel->getName());
        return;
    }
    channel->setTopic(params[1]);
    broadcast(*channel, ":" + client.getPrefix() + " TOPIC " + channel->getName() +
              " :" + params[1] + "\r\n");
}
