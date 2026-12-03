// Guest side of the networked chess game: connects to a host, does the handshake, then plays.
// Build: make chess_client
// Run:   ./chess_client <host> <port>
//        ./chess_client 127.0.0.1 5000
#include <cstdlib>
#include <iostream>
#include <string>

#include "chess.h"
#include "connection.h"
#include "netgame.h"
#include "protocol.h"

using namespace std;

static void usage(const char *program) {
    cerr << "usage: " << program << " <host> <port>\n"
         << "  host   the address the HOST gives you: the IP printed by chess_server\n"
         << "         (same Wi-Fi/LAN), 127.0.0.1 (same computer), or the host's public IP\n"
         << "  port   the port number the host started chess_server with\n";
}

int main(int argc, char **argv) {
    if(argc != 3) {
        usage(argv[0]);
        return 1;
    }

    string host = argv[1];
    int port = atoi(argv[2]);
    if(port < 1 || port > 65535) {
        cerr << "Port must be between 1 and 65535.\n";
        return 1;
    }

    Connection conn = Connection::connectTo(host, port);
    if(!conn.isOpen()) return 1;

    // ---- handshake: send  HELLO <version>, expect  WELCOME <your-color> ----
    if(!conn.sendLine("HELLO " + to_string(PROTOCOL_VERSION))) {
        cerr << "Could not send HELLO.\n";
        return 1;
    }

    string line;
    RecvStatus got = conn.recvLine(line, HANDSHAKE_TIMEOUT_MS);
    if(got == RECV_TIMEOUT) {
        cerr << "The host did not answer within " << HANDSHAKE_TIMEOUT_MS / 1000 << " seconds.\n";
        return 1;
    }
    if(got != RECV_OK) {
        cerr << "The host disconnected during the handshake.\n";
        return 1;
    }

    // send the name if the server needs it (pmyers)
    if(line == "NICK") {
        string name;
        if(!readNickname(name)){
          return 1;
        }
        if(!conn.sendLine("NICK :" + name)){
          return 1;
        }
    }

    if((line == "NICK") || (line == "WAIT")) {
        cout << "Waiting for the host to finish scoreboard setup...\n" << flush;
        if(conn.recvLine(line, -1) != RECV_OK) {
            cerr << "The host could not start the game.\n";
            return 1;
        }
    }

    Message reply;
    if(!parseMessage(line, reply)) {
        cerr << "The host sent something that is not part of the chess protocol.\n";
        return 1;
    }
    if(reply.verb == "ERR") {
        cerr << "The host refused the connection: " << (reply.hasTrailing ? reply.trailing : "no reason given") << "\n";
        return 1;
    }
    if(reply.verb != "WELCOME" || reply.params.size() != 1 || reply.hasTrailing ||
       (reply.params[0] != "white" && reply.params[0] != "black")) {
        cerr << "Expected WELCOME <white|black> from the host.\n";
        return 1;
    }

    int myColor = (reply.params[0] == "white") ? 0 : 1;

    // get the name and score for each player (pmyers)
    cout << "\nScoreboard\n";
    for(int i = 0; i < 2; i++) {
        string name, score;
        if(conn.recvLine(name, HANDSHAKE_TIMEOUT_MS) != RECV_OK){
          return 1;
        }
        if(conn.recvLine(score, HANDSHAKE_TIMEOUT_MS) != RECV_OK){
          return 1;
        }

        cout << name << score << "\n";
    }

    NetGame game(conn, myColor);
    game.run();
    return 0;
}
