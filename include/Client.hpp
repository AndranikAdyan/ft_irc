#ifndef CLIENT_HPP
#define CLIENT_HPP

#include <set>
#include <string>
#include <vector>

class Client {
public:
    explicit Client(int fd);

    int getFd() const;
    const std::string &getNickname() const;
    const std::string &getUsername() const;
    const std::string &getRealname() const;
    std::string getPrefix() const;
    void setNickname(const std::string &nickname);
    void setUser(const std::string &username, const std::string &realname);

    bool isPasswordAccepted() const;
    bool isRegistered() const;
    bool isQuitting() const;
    bool isCloseRequested() const;
    void setPasswordAccepted(bool accepted);
    void setRegistered(bool registered);
    void markQuitting();

    const std::set<std::string> &getChannels() const;
    void addChannel(const std::string &key);
    void removeChannel(const std::string &key);

    void appendInput(const char *data, std::size_t length);
    std::vector<std::string> extractCommands();
    std::size_t inputSize() const;
    void clearInput();

    void queueOutput(const std::string &message);
    bool hasOutput() const;
    const char *outputData() const;
    std::size_t outputSize() const;
    void consumeOutput(std::size_t length);

private:
    int _fd;
    bool _passwordAccepted;
    bool _registered;
    bool _quitting;
    bool _closeRequested;
    std::string _nickname;
    std::string _username;
    std::string _realname;
    std::set<std::string> _channels;
    std::string _input;
    std::string _output;
    std::size_t _outputOffset;
};

#endif
