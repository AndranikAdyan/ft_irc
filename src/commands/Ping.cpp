#include "Server.hpp"
#include "Replies.hpp"

void Server::cmdPing(Client &client, const Params &params) {
    if (params.empty()) {
        numeric(client, ERR_NOORIGIN, ":No origin specified");
        return;
    }
    client.queueOutput(":" SERVER_NAME " PONG " SERVER_NAME " :" + params[0] + "\r\n");
}
