#include "Channel.hpp"
#include "utils.hpp"

Channel::Channel()
    : _inviteOnly(false), _topicRestricted(false), _hasKey(false),
      _hasLimit(false), _limit(0) {}

Channel::Channel(const std::string &name)
    : _name(name), _inviteOnly(false), _topicRestricted(false), _hasKey(false),
      _hasLimit(false), _limit(0) {}

const std::string &Channel::getName() const { return _name; }
const std::string &Channel::getTopic() const { return _topic; }
const std::string &Channel::getKey() const { return _key; }
std::size_t Channel::getLimit() const { return _limit; }
const std::set<int> &Channel::getMembers() const { return _members; }
void Channel::setTopic(const std::string &topic) { _topic = topic; }

bool Channel::isInviteOnly() const { return _inviteOnly; }
bool Channel::isTopicRestricted() const { return _topicRestricted; }
bool Channel::hasKey() const { return _hasKey; }
bool Channel::hasLimit() const { return _hasLimit; }
bool Channel::isFull() const { return _hasLimit && _members.size() >= _limit; }
void Channel::setInviteOnly(bool enabled) { _inviteOnly = enabled; }
void Channel::setTopicRestricted(bool enabled) { _topicRestricted = enabled; }

void Channel::setKey(const std::string &key) {
    _hasKey = true;
    _key = key;
}

void Channel::clearKey() {
    _hasKey = false;
    _key.clear();
}

void Channel::setLimit(std::size_t limit) {
    _hasLimit = true;
    _limit = limit;
}

void Channel::clearLimit() {
    _hasLimit = false;
    _limit = 0;
}

std::string Channel::modeString(bool withArguments) const {
    std::string flags = "+";
    std::string arguments;
    if (_inviteOnly)
        flags += "i";
    if (_topicRestricted)
        flags += "t";
    if (_hasKey) {
        flags += "k";
        if (withArguments)
            arguments += " " + _key;
    }
    if (_hasLimit) {
        flags += "l";
        if (withArguments)
            arguments += " " + toString(_limit);
    }
    return flags + arguments;
}

bool Channel::isEmpty() const { return _members.empty(); }
bool Channel::isMember(int fd) const { return _members.count(fd) != 0; }
bool Channel::isOperator(int fd) const { return _operators.count(fd) != 0; }
bool Channel::isInvited(int fd) const { return _invited.count(fd) != 0; }

void Channel::addMember(int fd) {
    if (_members.empty())
        _operators.insert(fd);
    _members.insert(fd);
    _invited.erase(fd);
}

// Returns the member promoted to operator when the last operator leaves,
// or -1 when nobody was promoted.
int Channel::removeMember(int fd) {
    _members.erase(fd);
    _operators.erase(fd);
    if (!_operators.empty() || _members.empty())
        return -1;
    int promoted = *_members.begin();
    _operators.insert(promoted);
    return promoted;
}

void Channel::addOperator(int fd) { _operators.insert(fd); }
void Channel::removeOperator(int fd) { _operators.erase(fd); }
void Channel::invite(int fd) { _invited.insert(fd); }
void Channel::uninvite(int fd) { _invited.erase(fd); }
