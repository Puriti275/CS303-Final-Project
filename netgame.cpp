#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include <poll.h>
#include <unistd.h>

#include "netgame.h"

using namespace std;

static string trim(const string &s) {
    size_t first = 0;
    while(first < s.size() && isspace(static_cast<unsigned char>(s[first]))) first++;
    size_t last = s.size();
    while(last > first && isspace(static_cast<unsigned char>(s[last - 1]))) last--;
    return s.substr(first, last - first);
}

// stop at enter so the name doesnt get mixed up with the first move (pmyers)
bool readNickname(string &name) {
    int i = 1;
    while(i == 1) {
        cout << "Your scoreboard nickname: " << flush;
        name.clear();
        char ch;
        while(i == 1) {
            ssize_t n = read(STDIN_FILENO, &ch, 1);
            if(n < 0 && errno == EINTR) continue;
            if(n <= 0) return false;
            if(ch == '\n') break;
            name += ch;
        }
        name = trim(name);
        return true;
    }
}

static string lowerCase(string s) {
    for(size_t i = 0; i < s.size(); i++) s[i] = static_cast<char>(tolower(static_cast<unsigned char>(s[i])));
    return s;
}

NetGame::NetGame(Connection &connection, int color)
    : conn(connection), myColor(color),
      over(false), promptShown(false), pending(NOTHING) {
}

int NetGame::opponentColor() const {
    return 1 - myColor;
}

// ---- the main loop ----
// poll() sleeps until the keyboard OR the socket has something. That is what lets
// resign work any time, and lets us notice a dropped connection while it is the other player's turn.

NetGame::Result NetGame::run() {
    cout << "\nYou are " << ChessBoard::colorName(myColor) << ". White moves first.\n";
    showHelp();
    board.display();
    showPrompt();

    // The handshake may have pulled more than one line off the socket. poll() cannot see bytes that
    // are already in our buffer, so handle those lines now or they would sit there unnoticed.
    processIncoming();

    bool keyboardOpen = true;
    while(!over) {
        struct pollfd fds[2];
        fds[0].fd = keyboardOpen ? STDIN_FILENO : -1;     // poll() skips negative descriptors
        fds[0].events = POLLIN;
        fds[0].revents = 0;
        fds[1].fd = conn.fd();
        fds[1].events = POLLIN;
        fds[1].revents = 0;

        if(poll(fds, 2, -1) < 0) {
            if(errno == EINTR) continue;
            perror("poll");
            break;
        }

        // from the opponent
        if(fds[1].revents & (POLLIN | POLLHUP | POLLERR)) {
            RecvStatus got = conn.readAvailable();
            if(got == RECV_CLOSED) {
                result = OPPONENT_LEFT;
                note("Your opponent disconnected.");
                over = true;
                break;
            }
            if(got == RECV_ERROR) {
                result = OPPONENT_LEFT;
                note("The connection failed.");
                over = true;
                break;
            }

            processIncoming();
        }

        // from the keyboard
        if(!over && (fds[0].revents & (POLLIN | POLLHUP))) {
            char chunk[512];
            ssize_t n = read(STDIN_FILENO, chunk, sizeof(chunk));
            if(n <= 0) {
                keyboardOpen = false;        // Ctrl-D or closed input: leave the game
                promptShown = false;
                leave();
            }
            else {
                keyboardBuffer.append(chunk, static_cast<size_t>(n));
                size_t end;
                while(!over && (end = keyboardBuffer.find('\n')) != string::npos) {
                    string line = keyboardBuffer.substr(0, end);
                    keyboardBuffer.erase(0, end + 1);
                    promptShown = false;     // the Enter key moved the cursor to a fresh line
                    handleKeyboardLine(line);
                }
            }
        }

        if(!over && !promptShown) showPrompt();
    }

    if(promptShown) cout << "\n";
    cout << "Thanks for playing!\n";
    return result;
}

// One recv() can deliver several lines (or half of one), so handle every COMPLETE line that is
// waiting in the buffer and leave a partial line there for the next recv() to finish.
void NetGame::processIncoming() {
    string line;
    LineStatus status;
    while(!over && (status = conn.nextLine(line)) != LINE_NONE) {
        if(status == LINE_TOO_LONG) {
            sendError(ERR_TOO_LONG, "line longer than " + to_string(MAX_LINE) + " bytes");
            note("Your opponent sent a line that was too long; closing the connection.");
            over = true;
            break;
        }
        handleNetworkLine(line);
    }
}

// ---- what I type ----

void NetGame::handleKeyboardLine(const string &rawLine) {
    string line = trim(rawLine);
    if(line.empty()) return;

    size_t space = line.find(' ');
    string word = lowerCase(line.substr(0, space));
    string rest = (space == string::npos) ? "" : trim(line.substr(space + 1));

    if(word == "quit" || word == "exit" || word == "q") { leave(); return; }
    if(word == "help" || word == "?") { showHelp(); return; }
    if(word == "resign") { sendResign(); return; }

    // anything else should be a move: "e2e4", "e2 e4", "move e2 e4"
    string text = lowerCase(line);
    if(word == "move" || word == "m") text = lowerCase(rest);

    string compact;
    for(size_t i = 0; i < text.size(); i++) {
        if(!isspace(static_cast<unsigned char>(text[i]))) compact += text[i];
    }
    tryMyMove(compact);
}

// Two-step move: check it here, ask the opponent, and only change MY board when they say OK.
// That way a rejected move leaves both boards exactly as they were.
void NetGame::tryMyMove(const string &moveText) {
    int fromRow, fromCol, toRow, toCol;
    if(!ChessBoard::parseMove(moveText, fromRow, fromCol, toRow, toCol)) {
        cout << "I didn't understand that. Type a move like e2e4, or 'help'.\n";
        return;
    }
    if(pending != NOTHING) {
        cout << "Still waiting for your opponent to answer your last request.\n";
        return;
    }
    if(board.sideToMove() != myColor) {
        cout << "It is not your turn.\n";
        return;
    }

    string error;
    if(!board.isLegalMove(fromRow, fromCol, toRow, toCol, myColor, error)) {
        cout << "Illegal move: " << error << ".\n";
        return;
    }

    if(!conn.sendLine("MOVE " + moveText)) {
        result = OPPONENT_LEFT;
        note("Lost the connection while sending your move.");
        over = true;
        return;
    }
    pending = MOVE_REQUEST;
    pendingMove = moveText;
    cout << "Move sent; waiting for your opponent to confirm...\n";
}

void NetGame::sendResign() {
    if(pending != NOTHING) {
        cout << "Still waiting for your opponent to answer your last request.\n";
        return;
    }
    if(!conn.sendLine("RESIGN")) {
        result = OPPONENT_LEFT;
        note("Lost the connection.");
        over = true;
        return;
    }
    pending = RESIGN_REQUEST;
}

void NetGame::leave() {
    note("You left the game.");
    over = true;
}

// ---- what arrives from the opponent ----

void NetGame::handleNetworkLine(const string &line) {
    Message msg;
    if(!parseMessage(line, msg)) {
        sendError(ERR_MALFORMED, "could not parse that line");
        return;
    }

    if(msg.verb == "MOVE") onMove(msg);
    else if(msg.verb == "RESIGN") onResign();
    else if(msg.verb == "OK") onOk();
    else if(msg.verb == "ERR") onErr(msg);
    else if(msg.verb == "HELLO") sendError(ERR_WRONG_STATE, "the handshake is already done");
    else if(msg.verb == "WELCOME") { /* a stray reply: replies are never answered */ }
    else sendError(ERR_MALFORMED, "unknown message");
}

// The opponent asks to make a move. Every request gets exactly one reply: OK or ERR.
void NetGame::onMove(const Message &msg) {
    if(over || pending == RESIGN_REQUEST) {
        sendError(ERR_GAME_OVER, "the game is over");
        return;
    }

    int fromRow, fromCol, toRow, toCol;
    if(msg.params.size() != 1 || msg.hasTrailing ||
       !ChessBoard::parseMove(msg.params[0], fromRow, fromCol, toRow, toCol)) {
        sendError(ERR_MALFORMED, "usage: MOVE <from><to>, for example MOVE e2e4");
        return;
    }
    if(board.sideToMove() != opponentColor()) {
        sendError(ERR_NOT_YOUR_TURN, "it is not your turn");
        return;
    }

    string error;
    if(!board.tryMove(fromRow, fromCol, toRow, toCol, opponentColor(), error)) {
        sendError(ERR_ILLEGAL_MOVE, error);
        return;
    }

    conn.sendLine("OK");
    note("Your opponent moved " + msg.params[0] + ".");
    board.display();
}

void NetGame::onResign() {
    conn.sendLine("OK");
    result = pending == RESIGN_REQUEST ? BOTH_RESIGNED : OPPONENT_RESIGNED;
    if(pending == RESIGN_REQUEST) note("You both resigned at the same moment. Call it a draw.");
    else note("Your opponent resigned. You win!");
    over = true;
}

// OK answers whichever request I have outstanding.
void NetGame::onOk() {
    if(pending == MOVE_REQUEST) {
        int fromRow, fromCol, toRow, toCol;
        string error;
        ChessBoard::parseMove(pendingMove, fromRow, fromCol, toRow, toCol);
        pending = NOTHING;

        // I checked this move with isLegalMove before sending it, so this should never fail
        if(!board.tryMove(fromRow, fromCol, toRow, toCol, myColor, error)) {
            note("Internal error: could not apply my own move (" + error + "). The boards may be out of sync.");
            over = true;
            return;
        }
        note("Your move " + pendingMove + " was accepted.");
        board.display();
    }
    else if(pending == RESIGN_REQUEST) {
        pending = NOTHING;
        result = RESIGNED;
        note("You resigned.");
        over = true;
    }
    // an OK with nothing pending is ignored
}

void NetGame::onErr(const Message &msg) {
    int code = msg.params.empty() ? 0 : atoi(msg.params[0].c_str());
    string text = msg.hasTrailing ? msg.trailing : "no reason given";

    Pending was = pending;
    pending = NOTHING;

    if(was == MOVE_REQUEST) {
        note("Your move was rejected (" + errorName(code) + ": " + text + "). It is still your turn.");
    }
    else if(was == RESIGN_REQUEST) {
        note("Resigning did not work (" + errorName(code) + ": " + text + ").");
        if(code == ERR_GAME_OVER) over = true;
    }
    // an ERR with nothing pending is ignored
}

// ---- small helpers ----

void NetGame::sendError(int code, const string &text) {
    conn.sendLine(errorLine(code, text));
}

void NetGame::note(const string &text) {
    if(promptShown) cout << "\n";
    cout << text << endl;
    promptShown = false;
}

void NetGame::showPrompt() {
    if(over) return;

    if(pending != NOTHING) cout << "(waiting for your opponent) > ";
    else if(board.sideToMove() == myColor) cout << "Your move (" << ChessBoard::colorName(myColor) << ") > ";
    else cout << "Opponent's turn (you can still resign) > ";
    cout << flush;
    promptShown = true;
}

void NetGame::showHelp() {
    cout << "\nCommands:\n"
         << "  e2e4 (or: e2 e4)   move the piece on the first square to the second - your turn only\n"
         << "  resign             give up the game\n"
         << "  help               show this list\n"
         << "  quit               leave the game\n\n";
}
