#include "Server.hpp"
#include "Replies.hpp"

void Server::cmdWho(Client &client, const Params &params) {
    std::string mask = params.empty() ? "*" : params[0];
    Channel *channel = findChannel(mask);
    if (channel != 0) {
        const std::set<int> &members = channel->getMembers();
        std::set<int>::const_iterator member = members.begin();
        while (member != members.end()) {
            Client *memberClient = getClient(*member);
            if (memberClient != 0)
                sendWhoReply(client, channel->getName(), *memberClient, channel->isOperator(*member));
            ++member;
        }
    } else {
        Client *target = findUser(mask);
        if (target != 0)
            sendWhoReply(client, "*", *target, false);
    }
    numeric(client, RPL_ENDOFWHO, mask + " :End of /WHO list");
}
