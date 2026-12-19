#include "Server.hpp"
#include "Replies.hpp"

void Server::cmdInvite(Client &client, const Params &params) {
    if (params.size() < 2) {
        errNeedMoreParams(client, "INVITE");
        return;
    }
    Client *target = findUser(params[0]);
    if (target == 0) {
        errNoSuchNick(client, params[0]);
        return;
    }
    Channel *channel = findChannel(params[1]);
    if (channel == 0) {
        errNoSuchChannel(client, params[1]);
        return;
    }
    if (!channel->isMember(client.getFd())) {
        errNotOnChannel(client, channel->getName());
        return;
    }
    if (channel->isInviteOnly() && !channel->isOperator(client.getFd())) {
        errChanOpNeeded(client, channel->getName());
        return;
    }
    if (channel->isMember(target->getFd())) {
        numeric(client, ERR_USERONCHANNEL, target->getNickname() + " " + channel->getName() +
                " :is already on channel");
        return;
    }
    channel->invite(target->getFd());
    target->queueOutput(":" + client.getPrefix() + " INVITE " + target->getNickname() + " " +
                        channel->getName() + "\r\n");
    numeric(client, RPL_INVITING, target->getNickname() + " " + channel->getName());
}
