#include "Server.hpp"
#include "Replies.hpp"

#include <iostream>

void Server::sendTo(int fd, const std::string &message) {
    Client *client = getClient(fd);
    if (client != 0)
        client->queueOutput(message);
}

void Server::numeric(Client &client, const std::string &code, const std::string &text) {
    std::string nickname = client.getNickname().empty() ? "*" : client.getNickname();
    client.queueOutput(":" SERVER_NAME " " + code + " " + nickname + " " + text + "\r\n");
}

void Server::broadcast(const Channel &channel, const std::string &message, int exceptFd) {
    const std::set<int> &members = channel.getMembers();
    std::set<int>::const_iterator member = members.begin();
    while (member != members.end()) {
        if (*member != exceptFd)
            sendTo(*member, message);
        ++member;
    }
}

void Server::sendWelcome(Client &client) {
    numeric(client, RPL_WELCOME, ":Welcome to the IRC server!");
    numeric(client, RPL_YOURHOST, ":Your host is " SERVER_NAME);
    numeric(client, RPL_CREATED, ":This server was created " + _creationDate);
    numeric(client, RPL_MYINFO, SERVER_NAME " 1.0 o itklo");
    numeric(client, ERR_NOMOTD, ":MOTD File is missing");
    std::cerr << "[INFO] Client " << client.getFd() << " registered as "
              << client.getNickname() << std::endl;
}

void Server::sendNames(Client &client, const Channel &channel) {
    std::string names;
    const std::set<int> &members = channel.getMembers();
    std::set<int>::const_iterator member = members.begin();
    while (member != members.end()) {
        Client *memberClient = getClient(*member);
        if (memberClient != 0) {
            if (!names.empty())
                names += " ";
            if (channel.isOperator(*member))
                names += "@";
            names += memberClient->getNickname();
        }
        ++member;
    }
    numeric(client, RPL_NAMREPLY, "= " + channel.getName() + " :" + names);
    numeric(client, RPL_ENDOFNAMES, channel.getName() + " :End of /NAMES list");
}

void Server::sendWhoReply(Client &client, const std::string &channelName,
                          const Client &target, bool isOperator) {
    numeric(client, RPL_WHOREPLY, channelName + " " + target.getUsername() +
            " localhost " SERVER_NAME " " + target.getNickname() + " H" +
            (isOperator ? "@" : "") + " :0 " + target.getRealname());
}

void Server::errNeedMoreParams(Client &client, const std::string &command) {
    numeric(client, ERR_NEEDMOREPARAMS, command + " :Not enough parameters");
}

void Server::errNoSuchChannel(Client &client, const std::string &name) {
    numeric(client, ERR_NOSUCHCHANNEL, name + " :No such channel");
}

void Server::errNoSuchNick(Client &client, const std::string &nickname) {
    numeric(client, ERR_NOSUCHNICK, nickname + " :No such nick/channel");
}

void Server::errNotOnChannel(Client &client, const std::string &name) {
    numeric(client, ERR_NOTONCHANNEL, name + " :You're not on that channel");
}

void Server::errChanOpNeeded(Client &client, const std::string &name) {
    numeric(client, ERR_CHANOPRIVSNEEDED, name + " :You're not channel operator");
}
