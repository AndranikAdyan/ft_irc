#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

// Capability negotiation is not supported: advertise an empty list so
// clients that start with CAP LS continue with normal registration.
void Server::cmdCap(Client &client, const Params &params) {
    if (!params.empty() && toUpper(params[0]) == "LS")
        client.queueOutput(":" SERVER_NAME " CAP * LS :\r\n");
}
