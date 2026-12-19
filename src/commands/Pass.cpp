#include "Server.hpp"
#include "Replies.hpp"

void Server::cmdPass(Client &client, const Params &params) {
    if (client.isRegistered()) {
        numeric(client, ERR_ALREADYREGISTERED, ":You may not reregister");
        return;
    }
    if (params.empty()) {
        errNeedMoreParams(client, "PASS");
        return;
    }
    client.setPasswordAccepted(params[0] == _password);
    bool readyToRegister = !client.getNickname().empty() && !client.getUsername().empty();
    if (!client.isPasswordAccepted() && !readyToRegister)
        numeric(client, ERR_PASSWDMISMATCH, ":Password incorrect");
    completeRegistration(client);
}
