#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

void Server::cmdNames(Client &client, const Params &params) {
    if (params.empty()) {
        numeric(client, RPL_ENDOFNAMES, "* :End of /NAMES list");
        return;
    }
    std::vector<std::string> names = splitList(params[0]);
    for (std::size_t i = 0; i < names.size(); ++i) {
        Channel *channel = findChannel(names[i]);
        if (channel == 0)
            numeric(client, RPL_ENDOFNAMES, names[i] + " :End of /NAMES list");
        else
            sendNames(client, *channel);
    }
}
