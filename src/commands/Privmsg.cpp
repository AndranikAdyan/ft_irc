#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

void Server::cmdPrivmsg(Client &client, const Params &params) {
    deliverMessage(client, params, false);
}

void Server::cmdNotice(Client &client, const Params &params) {
    deliverMessage(client, params, true);
}

// NOTICE must never trigger automatic replies, so errors are only sent
// for PRIVMSG.
void Server::deliverMessage(Client &client, const Params &params, bool notice) {
    if (params.empty() || params[0].empty()) {
        if (!notice)
            numeric(client, ERR_NORECIPIENT, ":No recipient given");
        return;
    }
    if (params.size() < 2 || params[1].empty()) {
        if (!notice)
            numeric(client, ERR_NOTEXTTOSEND, ":No text to send");
        return;
    }
    std::vector<std::string> targets = splitList(params[0]);
    for (std::size_t i = 0; i < targets.size(); ++i)
        deliverTo(client, targets[i], params[1], notice);
}

void Server::deliverTo(Client &client, const std::string &target,
                       const std::string &text, bool notice) {
    std::string command = notice ? " NOTICE " : " PRIVMSG ";
    if (target[0] == '#') {
        Channel *channel = findChannel(target);
        if (channel == 0) {
            if (!notice)
                errNoSuchChannel(client, target);
            return;
        }
        if (!channel->isMember(client.getFd())) {
            if (!notice)
                numeric(client, ERR_CANNOTSENDTOCHAN, channel->getName() + " :Cannot send to channel");
            return;
        }
        broadcast(*channel, ":" + client.getPrefix() + command + channel->getName() +
                  " :" + text + "\r\n", client.getFd());
        return;
    }
    Client *recipient = findUser(target);
    if (recipient == 0) {
        if (!notice)
            errNoSuchNick(client, target);
        return;
    }
    recipient->queueOutput(":" + client.getPrefix() + command + recipient->getNickname() +
                           " :" + text + "\r\n");
}
