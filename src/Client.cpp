#include "Client.hpp"

static const std::size_t MAX_OUTPUT = 65536;

Client::Client(int fd)
    : _fd(fd), _passwordAccepted(false), _registered(false), _quitting(false),
      _closeRequested(false), _outputOffset(0) {}

int Client::getFd() const { return _fd; }
const std::string &Client::getNickname() const { return _nickname; }
const std::string &Client::getUsername() const { return _username; }
const std::string &Client::getRealname() const { return _realname; }

std::string Client::getPrefix() const {
    return _nickname + "!" + _username + "@localhost";
}

void Client::setNickname(const std::string &nickname) { _nickname = nickname; }

void Client::setUser(const std::string &username, const std::string &realname) {
    _username = username;
    _realname = realname;
}

bool Client::isPasswordAccepted() const { return _passwordAccepted; }
bool Client::isRegistered() const { return _registered; }
bool Client::isQuitting() const { return _quitting; }
bool Client::isCloseRequested() const { return _closeRequested; }
void Client::setPasswordAccepted(bool accepted) { _passwordAccepted = accepted; }
void Client::setRegistered(bool registered) { _registered = registered; }
void Client::markQuitting() { _quitting = true; }

const std::set<std::string> &Client::getChannels() const { return _channels; }
void Client::addChannel(const std::string &key) { _channels.insert(key); }
void Client::removeChannel(const std::string &key) { _channels.erase(key); }

void Client::appendInput(const char *data, std::size_t length) {
    _input.append(data, length);
}

std::vector<std::string> Client::extractCommands() {
    std::vector<std::string> commands;
    std::size_t end;
    while ((end = _input.find('\n')) != std::string::npos) {
        std::string command = _input.substr(0, end);
        _input.erase(0, end + 1);
        if (!command.empty() && command[command.size() - 1] == '\r')
            command.erase(command.size() - 1);
        commands.push_back(command);
    }
    return commands;
}

std::size_t Client::inputSize() const { return _input.size(); }
void Client::clearInput() { _input.clear(); }

// A client that does not read its data is disconnected instead of growing
// the buffer forever.
void Client::queueOutput(const std::string &message) {
    if (message.size() > MAX_OUTPUT || _output.size() > MAX_OUTPUT - message.size()) {
        _closeRequested = true;
        return;
    }
    _output.append(message);
}

bool Client::hasOutput() const { return _outputOffset < _output.size(); }
const char *Client::outputData() const { return _output.data() + _outputOffset; }
std::size_t Client::outputSize() const { return _output.size() - _outputOffset; }

void Client::consumeOutput(std::size_t length) {
    _outputOffset += length;
    if (_outputOffset >= _output.size()) {
        _output.clear();
        _outputOffset = 0;
    }
}
