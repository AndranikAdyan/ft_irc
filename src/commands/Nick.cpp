#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

void Server::cmdNick(Client &client, const Params &params) {
    if (params.empty() || params[0].empty()) {
        numeric(client, ERR_NONICKNAMEGIVEN, ":No nickname given");
        return;
    }
    const std::string &nickname = params[0];
    if (!isValidNickname(nickname)) {
        numeric(client, ERR_ERRONEUSNICKNAME, nickname + " :Erroneous nickname");
        return;
    }
    Client *owner = findNickname(nickname);
    if (owner != 0 && owner != &client) {
        numeric(client, ERR_NICKNAMEINUSE, nickname + " :Nickname is already in use");
        return;
    }
    if (!client.isRegistered()) {
        client.setNickname(nickname);
        completeRegistration(client);
        return;
    }
    if (client.getNickname() == nickname)
        return;
    std::string message = ":" + client.getPrefix() + " NICK :" + nickname + "\r\n";
    client.setNickname(nickname);
    std::set<int> recipients = channelPeers(client);
    recipients.insert(client.getFd());
    std::set<int>::const_iterator recipient = recipients.begin();
    while (recipient != recipients.end()) {
        sendTo(*recipient, message);
        ++recipient;
    }
}
