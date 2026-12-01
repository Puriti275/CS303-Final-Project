#include "protocol.h"

using namespace std;

// Splits a line into  VERB, params, and trailing text.
//   "MOVE e2e4"           -> verb MOVE, params [e2e4]
//   "ERR 422 ILLEGAL_MOVE :no piece there" -> verb ERR, params [422, ILLEGAL_MOVE], trailing "no piece there"
// Fields are separated by exactly one space; the first " :" starts the trailing text.
bool parseMessage(const string &line, Message &out) {
    out = Message();

    if(line.empty()) return false;
    for(size_t i = 0; i < line.size(); i++) {
        unsigned char c = static_cast<unsigned char>(line[i]);
        if(c < 0x20 || c == 0x7f) return false;   // no control characters anywhere (blocks terminal-escape tricks)
    }

    string head = line;
    size_t colon = line.find(" :");
    if(colon != string::npos) {
        out.hasTrailing = true;
        out.trailing = line.substr(colon + 2);
        head = line.substr(0, colon);
    }

    // an empty field means a leading, trailing or doubled space
    vector<string> fields;
    size_t start = 0;
    while(true) {
        size_t space = head.find(' ', start);
        string field = head.substr(start, space == string::npos ? string::npos : space - start);
        if(field.empty()) return false;
        fields.push_back(field);
        if(space == string::npos) break;
        start = space + 1;
    }

    // the verb is capital letters only
    for(size_t i = 0; i < fields[0].size(); i++) {
        if(fields[0][i] < 'A' || fields[0][i] > 'Z') return false;
    }

    out.verb = fields[0];
    out.params.assign(fields.begin() + 1, fields.end());
    return true;
}

string errorName(int code) {
    switch(code) {
        case ERR_MALFORMED: return "MALFORMED";
        case ERR_WRONG_STATE: return "WRONG_STATE";
        case ERR_NOT_YOUR_TURN: return "NOT_YOUR_TURN";
        case ERR_GAME_OVER: return "GAME_OVER";
        case ERR_TOO_LONG: return "TOO_LONG";
        case ERR_ILLEGAL_MOVE: return "ILLEGAL_MOVE";
        case ERR_VERSION: return "VERSION_UNSUPPORTED";
    }
    return "ERROR";
}

string errorLine(int code, const string &text) {
    return "ERR " + to_string(code) + " " + errorName(code) + " :" + text;
}