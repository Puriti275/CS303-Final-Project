# Networked Chess

A two-player chess game for the terminal, written in C++. One player hosts, the other joins, and the two programs play over TCP using POSIX sockets. Built as the CS 303 final project.

Only the handshake, scoreboard names and records, moves and resignation cross the network. There is no chat.

## Features

- Play chess between two terminals, on one computer or across a network
- Custom text protocol with a version handshake, timeouts and error codes (see `CHESS_PROTOCOL.md`)
- Both programs check every move with their own copy of the rules, so the two boards cannot disagree
- Movement rules for every piece, including blocked paths and the pawn's two-square first move
- Scoreboard that keeps each player's wins, losses and resignations between games
- Colored board drawn in the terminal, with white at the bottom
- The host prints its network addresses as ready-to-run commands to send to the guest
- Builds on Linux and macOS. Windows players use WSL (see [Platform notes](#platform-notes))

## Quick start

You need a C++ compiler (`g++` or `clang++`) and `make`.

```
make
./chess_server 5050 white              # player 1 (host), terminal 1
./chess_client 127.0.0.1 5050          # player 2 (guest), terminal 2
```

- The host plays white unless you write `black` after the port. The guest gets the other color.
- Use a port above 1024. Avoid 5000 and 7000 on macOS, where AirPlay uses them.
- For two different computers, give the guest the address the host prints when it starts.
- The first time you play, each player is asked for a scoreboard nickname.
- `./main` runs the original local game for two players at one keyboard. It does not use the network.

Other `make` targets: `make clean` removes `objects/` and the built programs, and `make run` starts the local game.

For setup on each system, see [Platform notes](#platform-notes). If something goes wrong, see [Troubleshooting](#troubleshooting).

## How to play

| Type                                 | Effect                  |
| ------------------------------------ | ----------------------- |
| `e2e4` (also `e2 e4` or `move e2e4`) | Move, on your turn only |
| `resign`                             | Give up the game        |
| `help`                               | List the commands       |
| `quit` (or `exit`, `q`, Ctrl-D)      | Leave the game          |

White moves first. The board is always drawn from white's side. The game ends when someone resigns or the connection closes. If both players resign at the same moment, it is a draw.

### Scoreboard

The host saves the two nicknames and every result in `scoreboard.chs`, in the folder it runs from, and both players see the totals when a game starts. Leaving a game counts as a loss. The names are reused for every game, so delete `scoreboard.chs` before you play if you want new names or a fresh record.

## Project layout

```
.
├── makefile                  builds everything; object files go in objects/
├── main.cpp                  local one-keyboard game
├── chess.h / chess.cpp       board and rules
├── connection.h / .cpp       socket and line framing
├── protocol.h / .cpp         message parsing, error codes, limits
├── netgame.h / .cpp          networked game loop
├── chess_server.cpp          host entry point
├── chess_client.cpp          guest entry point
├── scoreboard.chs            player names and past results, written by the host
└── CHESS_PROTOCOL.md         the protocol specification
```

The code is in layers. The rules (`chess`) never touch a socket, and the network code (`connection`, `protocol`, `netgame`) never knows a chess rule. The only shared surface is `isLegalMove` and `tryMove` in `chess.h`.

## How it works

1. The host listens on a port. The guest connects and sends `HELLO 1`.
2. The host checks the protocol version. If the scoreboard needs a name, it sends `NICK` to ask the guest for one, or `WAIT` while the host types theirs. Then it replies `WELCOME <color>` and sends the scoreboard.
3. On your turn, your program checks the move, sends `MOVE e2e4`, and waits.
4. The opponent checks the move with the same rules and answers `OK` or `ERR`.
5. On `OK`, both sides apply the move and the turn passes. On `ERR`, nothing changes.

| Message                     | Sent by            | Answered by                        |
| --------------------------- | ------------------ | ---------------------------------- |
| `HELLO <version>`           | guest              | `WELCOME`, `NICK`, `WAIT` or `ERR` |
| `NICK`                      | host               | `NICK :<name>`                     |
| `WAIT`                      | host               | nothing                            |
| `WELCOME <color>`           | host               | nothing                            |
| `MOVE <from><to>`           | the player to move | `OK` or `ERR`                      |
| `RESIGN`                    | either             | `OK`                               |
| `OK`                        | either             | nothing                            |
| `ERR <code> <NAME> :<text>` | either             | nothing                            |

Messages are lines of text ending in a newline, at most 256 bytes. TCP is a byte stream, so `Connection` buffers incoming bytes and hands back whole lines. Each program uses `poll()` to watch the keyboard and the socket together, so you can resign while waiting for your opponent. The full specification, including framing, timeouts, error codes and security notes, is in [`CHESS_PROTOCOL.md`](CHESS_PROTOCOL.md).

## Platform notes

| System  | Works?           | Notes                                                                                          |
| ------- | ---------------- | ---------------------------------------------------------------------------------------------- |
| Linux   | Yes              | `sudo apt install build-essential`                                                             |
| macOS   | Yes              | `xcode-select --install`. Allow the firewall prompt, and avoid ports 5000 and 7000.            |
| Windows | Only through WSL | The code uses POSIX headers such as `arpa/inet.h`, which native Windows compilers do not have. |

It was tested on Linux and macOS. The Windows steps have not been tried.

## Known limits

Two players can finish a game, but some chess rules are still missing. The rules live in `chess.cpp`, in `pieceCanReach` and `isLegalMove`.

- Pawn captures check the row but not the column, so a pawn can capture any enemy piece on the next row.
- No check, checkmate or stalemate, so a game ends by resignation for now.
- No castling, en passant or promotion.
- One game per run, and no rematch.
- No encryption or authentication, so anyone on the network path can read the game.

Both players must run the same build of the rules and the same protocol version.

## Troubleshooting

| What you see                                 | Fix                                                                        |
| -------------------------------------------- | -------------------------------------------------------------------------- |
| `arpa/inet.h: No such file or directory`     | You are compiling on native Windows. Use WSL.                              |
| `Address already in use`                     | The port is taken. Pick another.                                           |
| `Connection refused`                         | Nothing is listening. Start the host first and check the address and port. |
| Guest hangs, then times out                  | A firewall or wrong address. Allow the program through, or play over SSH.  |
| `makefile: *** missing separator`            | Windows line endings. Run `dos2unix makefile`.                             |
| You are not asked for a nickname             | `scoreboard.chs` already has names in it. Delete it to start again.        |

## Authors

Andrew Ellis, Parker Myers, Joy Showers

