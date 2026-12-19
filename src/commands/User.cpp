#include "Server.hpp"
#include "Replies.hpp"

// Same limit as common IRC servers; keeps the nick!user@host prefix short.
static const std::size_t USERLEN = 10;

void Server::cmdUser(Client &client, const Params &params) {
    if (client.isRegistered()) {
        numeric(client, ERR_ALREADYREGISTERED, ":You may not reregister");
        return;
    }
    if (params.size() < 4 || params[0].empty()) {
        errNeedMoreParams(client, "USER");
        return;
    }
    client.setUser(params[0].substr(0, USERLEN), params[3]);
    completeRegistration(client);
}
