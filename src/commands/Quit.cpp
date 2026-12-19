#include "Server.hpp"

void Server::cmdQuit(Client &client, const Params &params) {
    quitClient(client, params.empty() ? "Client Quit" : params[0]);
}
