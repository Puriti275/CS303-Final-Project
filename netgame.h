#pragma once

#include <string>

#include "chess.h"
#include "connection.h"
#include "protocol.h"

using namespace std;

bool readNickname(string &name);

// One networked game from one player's point of view: a board, a connection to the
// opponent, and the loop that watches the keyboard and the socket at the same time.
// Both programs (chess_server and chess_client) hand it a connected socket after the handshake.
class NetGame {
    public:

        NetGame(Connection &connection, int myColor);
        enum Result { LEFT, OPPONENT_LEFT, RESIGNED, OPPONENT_RESIGNED, BOTH_RESIGNED };
        Result run();                          // returns when the game is over or someone disconnects

    private:

        // A request I have sent and not had an answer to yet. Only one at a time (stop-and-wait).
        enum Pending { NOTHING, MOVE_REQUEST, RESIGN_REQUEST };

        ChessBoard board;
        Connection &conn;
        int myColor;                         // 0 = white, 1 = black
        Result result = LEFT;
        bool over;                           // the game ended or the connection is gone
        bool promptShown;
        Pending pending;
        string pendingMove;                  // my unanswered MOVE, e.g. "e2e4"; applied only after OK
        string keyboardBuffer;               // typed bytes that are not a full line yet

        // what I type
        void handleKeyboardLine(const string &line);
        void tryMyMove(const string &moveText);
        void sendResign();
        void leave();                        // quit locally; the opponent just sees the connection close

        // what arrives from the opponent
        void processIncoming();              // handle every complete line already buffered
        void handleNetworkLine(const string &line);
        void onMove(const Message &msg);
        void onResign();
        void onOk();
        void onErr(const Message &msg);

        // helpers
        int opponentColor() const;
        void sendError(int code, const string &text);
        void note(const string &text);       // prints a line without trampling the prompt
        void showPrompt();
        void showHelp();
};
