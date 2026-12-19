#include "Server.hpp"
#include "utils.hpp"

void Server::cmdPart(Client &client, const Params &params) {
    if (params.empty()) {
        errNeedMoreParams(client, "PART");
        return;
    }
    std::string reason = params.size() > 1 ? params[1] : client.getNickname();
    std::vector<std::string> names = splitList(params[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        Channel *channel = findChannel(names[i]);
        if (channel == 0)
            errNoSuchChannel(client, names[i]);
        else if (!channel->isMember(client.getFd()))
            errNotOnChannel(client, channel->getName());
        else
            leaveChannel(client, names[i], reason, true);
    }
}
