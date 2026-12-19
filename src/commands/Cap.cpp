#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

void Server::cmdCap(Client &client, const Params &params) {
    if (!params.empty() && toUpper(params[0]) == "LS")
        client.queueOutput(":" SERVER_NAME " CAP * LS :\r\n");
}
