#include "Server.hpp"
#include "Replies.hpp"
#include "utils.hpp"

void Server::cmdMode(Client &client, const Params &params) {
    if (params.empty() || params[0].empty()) {
        errNeedMoreParams(client, "MODE");
        return;
    }
    if (params[0][0] != '#') {
        userMode(client, params);
        return;
    }
    Channel *channel = findChannel(params[0]);
    if (channel == 0) {
        errNoSuchChannel(client, params[0]);
        return;
    }
    if (params.size() == 1) {
        bool member = channel->isMember(client.getFd());
        numeric(client, RPL_CHANNELMODEIS, channel->getName() + " " + channel->modeString(member));
        return;
    }
    // Clients request the ban list after joining; bans are not supported.
    if (params.size() == 2 && (params[1] == "b" || params[1] == "+b")) {
        numeric(client, RPL_ENDOFBANLIST, channel->getName() + " :End of channel ban list");
        return;
    }
    if (!channel->isOperator(client.getFd())) {
        errChanOpNeeded(client, channel->getName());
        return;
    }
    std::vector<ModeChange> changes;
    if (!parseModeChanges(client, *channel, params, changes))
        return;
    std::string flags;
    std::string arguments;
    char sign = 0;
    for (std::size_t i = 0; i < changes.size(); ++i) {
        applyModeChange(*channel, changes[i]);
        char current = changes[i].adding ? '+' : '-';
        if (current != sign) {
            flags += current;
            sign = current;
        }
        flags += changes[i].flag;
        if (!changes[i].argument.empty())
            arguments += " " + changes[i].argument;
    }
    if (flags.empty())
        return;
    broadcast(*channel, ":" + client.getPrefix() + " MODE " + channel->getName() + " " +
              flags + arguments + "\r\n");
}

// Validates every flag before anything is applied, so an invalid request
// never leaves the channel half-modified.
bool Server::parseModeChanges(Client &client, const Channel &channel,
                              const Params &params, std::vector<ModeChange> &changes) {
    const std::string &modes = params[1];
    std::size_t nextArgument = 2;
    bool adding = true;
    for (std::size_t i = 0; i < modes.size(); ++i) {
        char flag = modes[i];
        if (flag == '+' || flag == '-') {
            adding = flag == '+';
            continue;
        }
        if (std::string("itklo").find(flag) == std::string::npos) {
            numeric(client, ERR_UNKNOWNMODE, std::string(1, flag) + " :is unknown mode char to me");
            return false;
        }
        ModeChange change;
        change.flag = flag;
        change.adding = adding;
        change.target = -1;
        change.limit = 0;
        bool needsArgument = flag == 'o' || (adding && (flag == 'k' || flag == 'l'));
        if (needsArgument) {
            if (nextArgument >= params.size()) {
                errNeedMoreParams(client, "MODE");
                return false;
            }
            change.argument = params[nextArgument++];
        }
        if (flag == 'k' && adding && change.argument.empty()) {
            numeric(client, ERR_INVALIDKEY, channel.getName() + " :Key is not well-formed");
            return false;
        }
        if (flag == 'l' && adding && !parseLimit(change.argument, change.limit)) {
            numeric(client, ERR_NEEDMOREPARAMS, "MODE :Invalid user limit");
            return false;
        }
        if (flag == 'o') {
            Client *target = findUser(change.argument);
            if (target == 0) {
                errNoSuchNick(client, change.argument);
                return false;
            }
            if (!channel.isMember(target->getFd())) {
                numeric(client, ERR_USERNOTINCHANNEL, change.argument + " " + channel.getName() +
                        " :They aren't on that channel");
                return false;
            }
            change.target = target->getFd();
            change.argument = target->getNickname();
        }
        changes.push_back(change);
    }
    return true;
}

void Server::applyModeChange(Channel &channel, const ModeChange &change) {
    if (change.flag == 'i') {
        channel.setInviteOnly(change.adding);
    } else if (change.flag == 't') {
        channel.setTopicRestricted(change.adding);
    } else if (change.flag == 'k') {
        if (change.adding)
            channel.setKey(change.argument);
        else
            channel.clearKey();
    } else if (change.flag == 'l') {
        if (change.adding)
            channel.setLimit(change.limit);
        else
            channel.clearLimit();
    } else if (change.flag == 'o') {
        if (change.adding)
            channel.addOperator(change.target);
        else
            channel.removeOperator(change.target);
    }
}

void Server::userMode(Client &client, const Params &params) {
    Client *target = findUser(params[0]);
    if (target == 0) {
        errNoSuchNick(client, params[0]);
        return;
    }
    if (target != &client) {
        numeric(client, ERR_USERSDONTMATCH, ":Cannot change mode for other users");
        return;
    }
    if (params.size() == 1)
        numeric(client, RPL_UMODEIS, "+");
}
