#pragma once

#include <string>
#include <vector>

using namespace std;

// Everything both programs must agree on. The rules are written up in CHESS_PROTOCOL.md.
const int PROTOCOL_VERSION = 1;
const int HANDSHAKE_TIMEOUT_MS = 10000;

// Codes carried by  ERR <code> <NAME> :<description>
enum ErrorCode {
    ERR_MALFORMED = 400,        // could not parse the line, or unknown message
    ERR_WRONG_STATE = 401,      // known message, wrong time for it
    ERR_NOT_YOUR_TURN = 403,
    ERR_GAME_OVER = 409,
    ERR_TOO_LONG = 413,         // fatal: a line longer than MAX_LINE
    ERR_ILLEGAL_MOVE = 422,
    ERR_VERSION = 426           // fatal: protocol version not supported
};

// One parsed line:   VERB param param :trailing text
struct Message {
    string verb;
    vector<string> params;
    bool hasTrailing;
    string trailing;

    Message() : hasTrailing(false) {}
};

bool parseMessage(const string &line, Message &out);   // false if the line is malformed
string errorName(int code);                            // 422 -> "ILLEGAL_MOVE"
string errorLine(int code, const string &text);        // "ERR 422 ILLEGAL_MOVE :text"