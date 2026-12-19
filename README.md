*This project has been created as part of the 42 curriculum by aadyan, ganersis, miyolchy.*

# Description

`ft_irc` is a C++98 IRC server. Its goal is to provide a small TCP/IP IRC service that can be used by a real IRC client. The server accepts multiple clients through one non-blocking `poll()` loop and implements authentication, registration, channels, messaging, topics, and channel operator commands.

The implementation uses standard C++98 containers and a per-client input buffer. Socket reads and writes are performed only after the relevant descriptor is reported by `poll()`, and all client output is queued to keep slow clients from blocking the server.

## Project structure

```text
include/            Class declarations, reply codes and helpers
  Server.hpp        Server state and every member function, grouped by source file
  Client.hpp        One connection: registration state, input and output buffers
  Channel.hpp       Members, operators, invitations and channel modes
  Replies.hpp       Numeric reply codes (RFC 2812)
  utils.hpp         Parsing and validation helpers
src/
  main.cpp          Argument parsing, signal handling, server start
  Client.cpp        Client implementation
  Channel.cpp       Channel implementation
  utils.cpp         Line splitting, case folding, nickname/channel validation
  server/
    Server.cpp        Socket setup, start/stop, command table
    ServerLoop.cpp    poll() loop, accept, recv/send, line dispatch
    ServerClients.cpp Client lookup, leaving channels, QUIT and disconnects
    ServerReplies.cpp Message queueing, numerics, broadcasts, common errors
  commands/         One file per IRC command (JOIN, MODE, KICK, ...)
```

Each client has an input buffer (data is split into commands only when a full line has arrived) and an output buffer (sent only when `poll()` reports the socket writable). `Server::executeLine` splits a line into parameters and calls the handler registered for the command in `Server::registerCommands`.

# Instructions

Build with:

```sh
make
```

Run with a listening port and connection password:

```sh
./ircserv <port> <password>
```

Clients must send `PASS`, `NICK`, and `USER` before using IRC commands. The server supports `JOIN`, `PART`, `PRIVMSG`, `NOTICE`, `TOPIC`, `INVITE`, `KICK`, `MODE`, `PING`, `WHO`, `NAMES`, and `QUIT`. `JOIN`, `PART`, `PRIVMSG`, and `NOTICE` accept comma-separated targets.

Supported channel modes: `i` (invite-only), `t` (topic restricted to operators), `k` (channel key), `o` (operator privilege), and `l` (user limit).

For HexChat, create a network entry with server `127.0.0.1`, the selected port, and the server password. For Irssi, connect with:

```text
/connect -password secret 127.0.0.1 6667
```

Replace `secret` and `6667` with the password and port used to start `ircserv`.

## Testing with nc

```sh
nc -C 127.0.0.1 6667
PASS secret
NICK alice
USER alice 0 * :Alice
JOIN #general
PRIVMSG #general :hello
```

Partial commands are buffered until a full line arrives, so sending `com`, `man`, and `d` separately with `ctrl+D` is processed as one command.

# Resources

- RFC 2812, Internet Relay Chat: Client Protocol: https://www.rfc-editor.org/rfc/rfc2812
- `poll(2)`, `socket(2)`, and `fcntl(2)` system documentation
- The 42 ft_irc subject file in this repository

AI was used for specific implementation and review tasks: structuring the C++98 `Server`, `Client` and `Channel` classes, implementing the single `poll()`-driven socket loop in `src/server/ServerLoop.cpp`, implementing per-client command aggregation in `src/Client.cpp`, adding IRC registration/channel/operator command handling, reviewing protocol behaviour with irssi/HexChat-style command sequences, splitting the code into per-command source files, preparing the Makefile and README, and checking the code against the subject's non-blocking I/O and C++98 constraints. The project authors remain responsible for testing and reviewing the submitted code.
