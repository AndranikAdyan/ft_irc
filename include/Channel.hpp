#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <set>
#include <string>

class Channel {
public:
    Channel();
    explicit Channel(const std::string &name);

    const std::string &getName() const;
    const std::string &getTopic() const;
    const std::string &getKey() const;
    std::size_t getLimit() const;
    const std::set<int> &getMembers() const;
    void setTopic(const std::string &topic);

    bool isInviteOnly() const;
    bool isTopicRestricted() const;
    bool hasKey() const;
    bool hasLimit() const;
    bool isFull() const;
    void setInviteOnly(bool enabled);
    void setTopicRestricted(bool enabled);
    void setKey(const std::string &key);
    void clearKey();
    void setLimit(std::size_t limit);
    void clearLimit();
    std::string modeString(bool withArguments) const;

    bool isEmpty() const;
    bool isMember(int fd) const;
    bool isOperator(int fd) const;
    bool isInvited(int fd) const;
    void addMember(int fd);
    int removeMember(int fd);
    void addOperator(int fd);
    void removeOperator(int fd);
    void invite(int fd);
    void uninvite(int fd);

private:
    std::string _name;
    std::string _topic;
    bool _inviteOnly;
    bool _topicRestricted;
    bool _hasKey;
    std::string _key;
    bool _hasLimit;
    std::size_t _limit;
    std::set<int> _members;
    std::set<int> _operators;
    std::set<int> _invited;
};

#endif
