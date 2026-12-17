# Chess Over TCP: Protocol Version 1

| | |
|---|---|
| Status | Working draft, implemented by `chess_server` and `chess_client` |
| Version | 1 |
| Date | 2026-11-30 |
| Transport | TCP; the host picks the port (examples use 5000) |
| Encoding | UTF-8 text, one message per line |

This document is the contract between the two programs. If the code and this
document disagree, one of them has a bug. The protocol carries only what is needed
to play chess: a handshake, moves, and resignation. There is no chat and there are no
player names. Sections 3-5 are the bytes on the wire, 6-10 are behavior, and 11-13
are constraints and evolution.

## Contents

1. Purpose and Scope
2. Roles and Terminology
3. Transport
4. Message Framing
5. Message Syntax
6. Lifecycle and States
7. Message Reference
8. How a Move Works
9. Errors
10. Timeouts and Disconnects
11. Limits and Validation
12. Security Considerations
13. Versioning and Extensibility
14. Example Sessions
15. Where This Lives in the Code
16. Not in Version 1

---

## 1. Purpose and Scope

Two people play chess in two terminals, on one machine or two. Each program keeps
its own copy of the board, and the protocol keeps the two copies identical.

**Goals**
- Both boards always agree, even when a move is rejected.
- Text a human can read and type, so the host can be tested with `nc` before the
  guest program exists.
- The chess rules can change (blocking, pawn moves, check, ...) without changing
  the protocol. The protocol carries squares, not rules.

**Non-goals for version 1**
- Chat, player names, draw offers, clocks, move history, spectators.
- Encryption or accounts.
- Reconnecting to a game in progress.
- Detecting check or checkmate (the rules code does not do this yet).

## 2. Roles and Terminology

| Term | Meaning |
|---|---|
| Host | The program that listens for a connection (`chess_server`). |
| Guest | The program that connects (`chess_client`). |
| Color | `white` or `black`. White moves first. The host chooses its own color at startup, and the guest gets the other one. |
| Square | A file `a`-`h` and a rank `1`-`8`, written like `e7`, as labeled on the board that `display()` prints. |
| Request | A message that must be answered exactly once: `HELLO`, `MOVE`, `RESIGN`. |
| Reply | The answer to a request: `WELCOME`, `OK`, `ERR`. |

Host and guest only differ during the handshake. Once the game starts the two
programs are equals: either one can send any message that is legal at that moment.

MUST, SHOULD and MAY are used as in RFC 2119. In syntax lines, `<angle brackets>`
are required fields and `[square brackets]` are optional ones.

**Board orientation.** Squares mean exactly what `display()` labels them: black starts
on ranks 7-8 at the top, white on ranks 1-2 at the bottom, and white's first pawn move
reads `e2e4`. The board is always drawn from white's side, for both players.

## 3. Transport

- The protocol runs over TCP. The host listens on a port of its choosing and
  accepts exactly one connection; the guest connects to it.
- One connection is one game. When the connection closes, the game is over.
- There is no way to resume. Reconnecting means starting a new game.

TCP delivers a stream of bytes with no message boundaries, so the protocol
defines its own (section 4).

## 4. Message Framing

- A message is one line of text ending in a line feed (LF, `\n`).
- Receivers MUST also accept CRLF and drop the carriage return, so `telnet` works.
- Blank lines MUST be ignored.
- A line, counting its LF, MUST NOT be longer than 256 bytes.
- A receiver MUST keep reading until it sees an LF. One `recv()` can return half
  a message, or several messages at once, and both are normal.
- If 256 bytes arrive with no LF, or a complete line is longer than 256 bytes,
  the receiver sends `ERR 413 TOO_LONG` and closes the connection (framing is lost,
  so the error is fatal).

## 5. Message Syntax

```
message  = verb *( SP param ) [ SP ":" trailing ] LF
verb     = 1*( "A".."Z" )
param    = 1*( any byte except SP and control characters )
trailing = *( any byte except control characters )     ; may contain spaces
```

Parsing:
1. Find the first ` :` (a space and a colon). Everything after it is the trailing
   text, spaces included.
2. Split what is before it on single spaces. The first piece is the verb and the
   rest are the params.
3. An empty piece, which means a leading, trailing or doubled space, makes the
   line malformed.
4. A line containing any byte below `0x20` (other than the LF that ends it) or
   `0x7f` is malformed. This keeps terminal escape sequences out of the other
   player's screen.

Verbs are case-sensitive. `MOVE e2e4` is verb `MOVE` with one param. `ERR 422
ILLEGAL_MOVE :no piece there` is verb `ERR` with two params and the trailing text
`no piece there`. Trailing text is only used by `ERR`.

## 6. Lifecycle and States

```
        HOST                                   GUEST
   listen, accept  <------ TCP connect -------  connect
                   <------- HELLO 1 ---------   (HELLO_SENT)
   (AWAIT_HELLO)
   ------- WELCOME <color> ------------>
   PLAYING                                      PLAYING
        ...  MOVE / OK / ERR, RESIGN  ...
   OVER                                         OVER
```

| Message | During the handshake | While PLAYING |
|---|---|---|
| `HELLO` | The first message, guest to host | `ERR 401 WRONG_STATE` |
| `WELCOME` | The host's reply to `HELLO` | Ignored |
| `MOVE` | `ERR 401 WRONG_STATE` and the host closes | Only from the player whose turn it is |
| `RESIGN` | `ERR 401 WRONG_STATE` and the host closes | Allowed at any time |

- A known message used at the wrong time gets `401 WRONG_STATE`. An unknown verb
  gets `400 MALFORMED`.
- The game is OVER after a `RESIGN` is answered, or when the connection closes.
  Both programs then exit.

## 7. Message Reference

### 7.1 Summary

| Message | Sent by | Kind | Answered by |
|---|---|---|---|
| `HELLO <version>` | guest | request | `WELCOME` or `ERR` |
| `WELCOME <color>` | host | reply | nothing |
| `MOVE <from><to>` | the player to move | request | `OK` or `ERR` |
| `RESIGN` | either | request | `OK` |
| `OK` | either | reply | nothing |
| `ERR <code> <NAME> :<text>` | either | reply | nothing |

**Replies are never answered, and a reply with no matching request is ignored.**
That rule stops two programs from replying to each other's errors forever.

**Stop-and-wait.** A player MUST NOT send a new request while one of their own is
unanswered. Because there is at most one outstanding request per player, a reply
needs no ID: the next `OK` or `ERR` belongs to it.

### 7.2 Handshake

**HELLO**
```
Direction : guest -> host, the first message on the connection
Syntax    : HELLO <version>
Reply     : WELCOME <color>
Errors    : 426 VERSION_UNSUPPORTED (fatal), 400 MALFORMED, 401 WRONG_STATE
```
`<version>` is `1`. The host closes after any error here.

**WELCOME**
```
Direction : host -> guest
Syntax    : WELCOME <color>
```
`<color>` is the GUEST's color (`white` or `black`), so the host's color is the other
one.

### 7.3 Playing

**MOVE**
```
Direction : from the player whose turn it is, to the other player
Syntax    : MOVE <from><to>          example: MOVE e2e4
Reply     : OK
Errors    : 400 MALFORMED, 403 NOT_YOUR_TURN, 409 GAME_OVER, 422 ILLEGAL_MOVE
```
The text after `MOVE` is exactly four lowercase characters: two squares, no
space between them. The receiver checks, in this order:

1. If the game is over, or the receiver has just resigned: `409 GAME_OVER`.
2. If the text is not two valid squares: `400 MALFORMED`.
3. If it is not the sender's turn: `403 NOT_YOUR_TURN`.
4. If the rules refuse the move: `422 ILLEGAL_MOVE`, with the reason in the text.

Otherwise the receiver makes the move on its board, passes the turn, and replies
`OK`. Section 8 explains what the sender does and why.

**RESIGN**
```
Direction : either way
Syntax    : RESIGN
Reply     : OK        (the sender lost; the game is over)
```
If both players resign at the same moment, each answers `OK` and the game is a
draw.

### 7.4 Generic replies

```
OK
ERR <code> <NAME> :<description>        e.g.  ERR 422 ILLEGAL_MOVE :that piece cannot move there
```
Programs decide what to do from `<code>`. The name and description are for people
and may change.

## 8. How a Move Works

```
   Mover                                        Receiver
   isLegalMove(...)      <- check my own board first, send nothing if it fails
   MOVE e2e4         ------------------------->  check the turn and the rules
                                                 make the move, pass the turn
                     <-------------------------  OK
   make the move, pass the turn
```

- **The mover changes its own board only when `OK` arrives.** If the answer is
  `ERR`, nothing changed on either side, and it is still the mover's turn. If the
  mover changed its board first and the move were then rejected, the two boards
  would no longer match, and there would be no way to undo it.
- **Both programs run the same rules code.** The mover's pre-check and the
  receiver's check agree, so `ERR 422` should be rare. It exists for mismatched
  rule versions, bugs and modified clients.
- **Each program is the authority on its own board.** It checks every move it
  receives and never assumes the other side did.
- **Why a receiver checks the turn separately.** `403` and `422` call for different
  reactions: the first is a protocol mistake, the second is a rules disagreement.

## 9. Errors

| Code | Name | Meaning | Fatal |
|---|---|---|---|
| 400 | MALFORMED | The line could not be parsed, the verb is unknown, or a field is invalid | no |
| 401 | WRONG_STATE | A known message at the wrong time | no |
| 403 | NOT_YOUR_TURN | A `MOVE` from the player who is not to move | no |
| 409 | GAME_OVER | A `MOVE` after the game ended | no |
| 413 | TOO_LONG | A line over 256 bytes | yes |
| 422 | ILLEGAL_MOVE | The rules refuse the move | no |
| 426 | VERSION_UNSUPPORTED | The host does not speak the guest's version | yes |

After a fatal error, the program that sent it closes the connection. After a
non-fatal error the game continues, and the rejected request had no effect.
A line that cannot be parsed at all gets `400`, because the receiver cannot tell
what it was meant to be.

## 10. Timeouts and Disconnects

- **Handshake:** the host waits 10 seconds for `HELLO`; if nothing arrives it just
  closes the connection. The guest waits 10 seconds for `WELCOME`.
- **Thinking time:** none. Version 1 has no move clock.
- **Keepalive:** none. A connection that dies silently (a pulled cable, say) is only
  noticed when TCP gives up.
- **Closed connection:** if a program sees the connection close, it reports that the
  opponent disconnected, and the game ends.
- **Leaving:** typing `quit` (or pressing Ctrl-D) closes the connection. No message is
  sent; the other player just sees the connection close. `RESIGN` is the polite way
  to end a game.

## 11. Limits and Validation

| Item | Rule |
|---|---|
| Line length | At most 256 bytes including the LF |
| `MOVE` text | Exactly 4 characters: `[a-h][1-8][a-h][1-8]`, lowercase |
| Control characters | Any byte below `0x20` or equal to `0x7f` makes the whole line malformed |
| Outstanding requests | At most 1 per player |

A program MUST validate every field of every message before acting on it, and a
failed validation MUST leave its state unchanged. The mover's own keyboard input is
validated too: the program never sends a `MOVE` it already knows is illegal.

## 12. Security Considerations

- **No encryption, no accounts.** Anyone on the network path can read the game, and
  nothing proves who is on the other end.
- **Moves are checked by the receiver.** A modified client cannot make an illegal
  move happen on the other player's board, because that program checks it
  independently. A modified client can still stall or disconnect.
- **Untrusted input.** Everything from the network is hostile until validated:
  lengths, characters, squares, and counts.
- **Terminal safety.** Control characters are rejected in every line, so a message
  cannot move the cursor or recolor the other player's terminal.
- **Memory.** Lines are capped at 256 bytes and the buffer is checked before more
  is read, so a sender cannot make the receiver store an unbounded line.

## 13. Versioning and Extensibility

- The guest states its version in `HELLO`. A host that does not support it replies
  `ERR 426 VERSION_UNSUPPORTED :supported: 1` and closes.
- Any new message type, and any change to an existing message, needs a new version
  number.
- Reserved for later versions: a fifth character on `MOVE` for pawn promotion
  (`e7e8q`), and a `GAMEOVER` notice for checkmate and stalemate. In version 1,
  a five-character `MOVE` is `400 MALFORMED`.

## 14. Example Sessions

### 14.1 A short game

This was captured from a real run of `chess_server` and `chess_client`, as a proxy
saw it. The host plays white; the guest plays black.

```
Guest  HELLO 1
Host   WELCOME black
Host   MOVE e2e4                 white moves first
Guest  OK
Guest  MOVE e7e5
Host   OK
Host   MOVE g1f3
Guest  OK
Guest  RESIGN
Host   OK                        game over
```

### 14.2 Rejections

A well-behaved client checks first and never sends these. They show what a
receiver does with a bad request. In each pair the first line is what a hand-typed
or modified client sends; the second is the reply.

```
MOVE e7e5                        before it is black's turn
ERR 403 NOT_YOUR_TURN :it is not your turn

MOVE e8e4                        black king, four squares
ERR 422 ILLEGAL_MOVE :that piece cannot move there

MOVE a1a2                        black moving white's rook
ERR 422 ILLEGAL_MOVE :that piece belongs to the other player

MOVE e2e9                        no such square
ERR 400 MALFORMED :usage: MOVE <from><to>, for example MOVE e2e4

HELLO 1                          after the handshake
ERR 401 WRONG_STATE :the handshake is already done

FROB
ERR 400 MALFORMED :unknown message

SAY :hi                          chat is not part of the protocol
ERR 400 MALFORMED :unknown message
```

## 15. Where This Lives in the Code

### 15.1 Project layout

```
CS303-Final-Project/
├── makefile                  builds everything; object files go in objects/
├── .gitignore                objects/ and the built programs
├── CHESS_PROTOCOL.md         this document
├── main.cpp                  local one-keyboard game (ChessBoard::play)
├── chess.h / chess.cpp       the board and the rules
├── connection.h / .cpp       the socket and line framing
├── protocol.h / .cpp         parsing, error codes, limits
├── netgame.h / .cpp          the networked game loop
├── chess_server.cpp          host entry point: listen, handshake, play
├── chess_client.cpp          guest entry point: connect, handshake, play
└── objects/                  created by make: all the .o files
```

| File | What it owns |
|---|---|
| `connection.h/.cpp` | The socket and line framing (sections 3-4). Knows nothing about chess. |
| `protocol.h/.cpp` | Parsing (section 5), error codes (section 9), version and timeout constants. Knows nothing about sockets. |
| `chess.h/.cpp` | The board and the rules. `isLegalMove` and `tryMove` are the only rules entry points. Knows nothing about sockets. |
| `netgame.h/.cpp` | The game loop: reads the keyboard and the socket together, sends and answers messages (sections 7-8, 10). |
| `chess_server.cpp`, `chess_client.cpp` | The handshake (section 7.2), then hand off to `NetGame`. |
| `main.cpp` | The original local game. It does not use the network. |

Because the rules and the network never touch each other, one person can improve
the rules in `chess.cpp` while another works on `netgame.cpp`, and the only shared
surface is `isLegalMove` / `tryMove` in `chess.h`. Both players must run the same
build of the rules, and both programs must speak the same protocol version.

### 15.2 Build and run

```
make                                   # builds main, chess_server, chess_client
make clean                             # removes objects/ and the three programs

./chess_server <port> [white|black]    # host; plays white unless told otherwise
./chess_client <host> <port>           # guest; gets the other color

./chess_server 5000 white              # terminal 1
./chess_client 127.0.0.1 5000          # terminal 2 (use the host's IP across machines)
```

The host waits for one guest. White moves first, and the host's color is chosen with
the optional second argument. Neither program takes a name.

**What goes in `<host>`.** It is the address of the HOST's computer as the guest can
reach it, and it is not a name or a color. When `chess_server` starts it prints
the addresses it found, each already written as a ready-to-run `chess_client` command,
and the host sends one of those to the guest. Which one depends on where the guest is:

| Where the guest is | What the host gives them |
|---|---|
| Same computer (two terminals) | `127.0.0.1` (or `localhost`) |
| Same Wi-Fi or wired network (same router, same dorm or house) | The host's local address from the list, usually `192.168.x.x` or `10.x.x.x` |
| A different network (over the internet) | The host's public IP, and the host must forward the port (below) |

Notes for the host:
- Give the guest the port too. It is the number you passed to `chess_server`.
  Pick one above 1024, such as 5000.
- Local addresses change between networks. Re-read the list each time you start.
- If the server prints several addresses, use the one on your Wi-Fi or Ethernet
  interface (often `wlan0`, `en0` or `eth0`). Ignore `docker0` and `lo`.
- To list them yourself: `hostname -I` (Linux), `ipconfig getifaddr en0` (macOS),
  or `ipconfig` (Windows).
- Over the internet, your router must forward the port to your computer, and your
  public IP is what a site like "what is my IP" shows. Many campus and dorm
  networks (including eduroam) block incoming connections, so playing across
  different networks may not work. A free tunnel or VPN, such as Tailscale, gives each
  computer an address that works anywhere.
- Allow the program through your firewall if the guest times out. The guest sees
  "Connection refused" if nothing is listening on that port and "timed out" if a
  firewall is dropping it.

### 15.3 Commands while playing

| Type | Effect |
|---|---|
| `e2e4` (also `e2 e4` or `move e2e4`) | Move, on your turn only |
| `resign` | Give up the game (sends `RESIGN`) |
| `help` | List the commands |
| `quit` (or `exit`, `q`, Ctrl-D) | Leave; the connection closes |

### 15.4 Trying the host by hand

```
./chess_server 5000 white              # terminal 1
nc 127.0.0.1 5000                      # terminal 2, then type:  HELLO 1
```

## 16. Not in Version 1

- Chat and player names.
- Draw offers and acceptance (a request with a yes/no reply).
- Castling, en passant, promotion, check and checkmate, and the `GAMEOVER` notice
  that would report them.
- A move clock and a keepalive.
- Reconnecting, move history, and a way to resynchronize boards after a bug (sending
  the whole position in one message would be the usual approach).
- Message IDs, which would let several requests be outstanding at once.
