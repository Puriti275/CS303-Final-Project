// Host side of the networked chess game: waits for ONE opponent, does the handshake, then plays.
// Build: make chess_server
// Run:   ./chess_server <port> [white|black]
//        ./chess_server 5000 white
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include "chess.h"
#include "connection.h"
#include "netgame.h"
#include "protocol.h"

using namespace std;

static void usage(const char *program) {
    cerr << "usage: " << program << " <port> [white|black]\n"
         << "  port         the port to listen on (the guest connects to this)\n"
         << "  white|black  the color YOU play (default: white)\n";
}

// Prints this computer's IPv4 addresses, so the host knows what to give the guest.
static void showMyAddresses(int port) {
    struct ifaddrs *list = nullptr;
    if(getifaddrs(&list) != 0) return;

    cout << "Tell your opponent to run one of these:\n";
    bool any = false;
    for(struct ifaddrs *p = list; p != nullptr; p = p->ifa_next) {
        if(p->ifa_addr == nullptr || p->ifa_addr->sa_family != AF_INET) continue;
        if(!(p->ifa_flags & IFF_UP) || (p->ifa_flags & IFF_LOOPBACK)) continue;
        char text[INET_ADDRSTRLEN];
        const sockaddr_in *addr = reinterpret_cast<const sockaddr_in *>(p->ifa_addr);
        inet_ntop(AF_INET, &addr->sin_addr, text, sizeof(text));
        cout << "  ./chess_client " << text << " " << port << "    (" << p->ifa_name << ")\n";
        any = true;
    }
    freeifaddrs(list);
    if(!any) cout << "  (no network address found)\n";
    cout << "Same machine: ./chess_client 127.0.0.1 " << port << "\n"
         << "Same Wi-Fi or LAN: use the address above. Over the internet: use your public IP\n"
         << "with port " << port << " forwarded to this computer (see CHESS_PROTOCOL.md 15.2).\n";
}

// count the old games before adding this one (pmyers)
static string countScore(const string &file, bool host) {
    ifstream fin(file);
    int wins = 0, losses = 0, resignations = 0;
    string line;
    while(getline(fin, line)) {
        // the host result comes first in each game row (pmyers)
        string start = "Game started  ";
        if ((line.find(start) != 0) || (line.size() != (start.size() + 6))) {
            continue;
        }
        char result = line[start.size()];
        if (host == false) {
            result = line[line.size() - 1];
        }
        if (result == 'W') {
            wins++;
        }
        if ((result == 'L') || (result == 'R')) {
            losses++;
        }
        if ((result == 'R') || (result == 'D')) {
            resignations++;
        }
    }
    return "  wins " + to_string(wins) + "  losses " + to_string(losses)
         + "  resignations " + to_string(resignations);
}

int main(int argc, char **argv) {
    if(argc < 2 || argc > 3) {
        usage(argv[0]);
        return 1;
    }

    int port = atoi(argv[1]);
    if(port < 1 || port > 65535) {
        cerr << "Port must be between 1 and 65535.\n";
        return 1;
    }

    int hostColor = 0;
    if(argc == 3) {
        string color = argv[2];
        if(color == "white") hostColor = 0;
        else if(color == "black") hostColor = 1;
        else {
            usage(argv[0]);
            return 1;
        }
    }

    showMyAddresses(port);
    cout << "\nWaiting for an opponent on port " << port << "...\n" << flush;
    string peerIp;
    Connection conn = Connection::listenAndAccept(port, &peerIp);
    if(!conn.isOpen()) return 1;
    cout << "Connection from " << peerIp << ". Waiting for HELLO...\n";

    // ---- handshake: the first line must be  HELLO <version> ----
    string line;
    RecvStatus got = conn.recvLine(line, HANDSHAKE_TIMEOUT_MS);
    if(got == RECV_TIMEOUT) {
        cerr << "The opponent connected but never said HELLO.\n";
        return 1;
    }
    if(got == RECV_TOO_LONG) {
        conn.sendLine(errorLine(ERR_TOO_LONG, "line too long"));
        cerr << "The opponent sent a line that was too long.\n";
        return 1;
    }
    if(got != RECV_OK) {
        cerr << "The opponent disconnected before the handshake finished.\n";
        return 1;
    }

    Message hello;
    if(!parseMessage(line, hello)) {
        conn.sendLine(errorLine(ERR_MALFORMED, "could not parse that line"));
        return 1;
    }
    if(hello.verb != "HELLO") {
        conn.sendLine(errorLine(ERR_WRONG_STATE, "expected HELLO"));
        return 1;
    }
    if(hello.params.size() != 1 || hello.hasTrailing) {
        conn.sendLine(errorLine(ERR_MALFORMED, "usage: HELLO <version>"));
        return 1;
    }
    if(hello.params[0] != to_string(PROTOCOL_VERSION)) {
        conn.sendLine(errorLine(ERR_VERSION, "supported: " + to_string(PROTOCOL_VERSION)));
        cerr << "The opponent speaks protocol version " << hello.params[0] << ", not " << PROTOCOL_VERSION << ".\n";
        return 1;
    }

    // WELCOME <your-color>   (the color is the GUEST's color)
    int guestColor = 1 - hostColor;
    // adding the scoreboard idea maggie suggested! (pmyers)
    string file = "scoreboard.chs";
    ifstream existing(file);
    bool newFile = !existing.is_open();
    string hostText, guestText;
    if(!newFile) {

        // grab the two names from the file (pmyers)
        // ref: https://en.cppreference.com/w/cpp/string/basic_string/getline
        getline(existing, hostText);
        getline(existing, guestText);
        if(!existing || hostText.find("Host:") != 0 || guestText.find("Guest:") != 0) {
            cerr << "Could not read the player names in scoreboard.chs.\n";
            return 1;
        }
    }
    // these two bools were what I needed, as they were causing me TONS of issues.
    // 5 skips host and 6 skips guest
    // ref: https://eel.is/c++draft/string.view.find#15
    bool missingHost = newFile || hostText.find_first_not_of(" \t\r", 5) == string::npos;
    bool missingGuest = newFile || guestText.find_first_not_of(" \t\r", 6) == string::npos;
    if(missingHost || missingGuest) {
        string message;
        if(missingGuest) {
            message = "NICK";
        } else {
            message = "WAIT";
        }

        if(!conn.sendLine(message)){
          return 1;
        }
        if(missingHost) {
            string name;
            if(!readNickname(name)){
              return 1;
            }
            hostText = "Host: " + name;
        }

        if(missingGuest) {
            Message nick;
            if(conn.recvLine(line, -1) != RECV_OK || !parseMessage(line, nick) ||
               nick.verb != "NICK" || !nick.params.empty() ||
               nick.trailing.find_first_not_of(" \t\r") == string::npos) {
                cerr << "A guest nickname is needed to start the scoreboard.\n";
                return 1;
            }
            guestText = "Guest: " + nick.trailing;
        }
        char *temp = "tempscoreboard.chs";

        // only need temp file if old scoreboard is missing a name (pmyers)
        string outputFile = file;
        if(!newFile) outputFile = temp;
        ofstream setup(outputFile);
        setup << hostText << "\n" << guestText << "\n";

        if(newFile) {
            setup << "W = win, L = loss, R = resignation (loss), D = draw by mutual resignation\n" << "Game         Host Guest\n";
        } else {
            while(getline(existing, line)){
              setup << line << "\n";
            }
            if(!existing.eof() || existing.bad()){ 
              return 1; 
            }
        }
        existing.close();
        setup.close();

        // replace the old scoreboard after the history is copied over
        // rename ref: https://pubs.opengroup.org/onlinepubs/9799919799/functions/rename.html
        if(!setup || (!newFile && rename(temp, file.c_str()) != 0)) {
            cerr << "Could not save the scoreboard names.\n";
            return 1;
        }
    }

    string hostScore = countScore(file, true);
    string guestScore = countScore(file, false);

    // count this as a host loss if the host closes the game (pmyers)
    fstream score(file, ios::in | ios::out | ios::ate); // using iput output stream here similar to the hackeranks from last semester (pmyers)
    score << "Game started  ";

    // remember the result column (pmyers)
    // ref: https://en.cppreference.com/w/cpp/io/basic_ostream/tellp
    streampos spot = score.tellp();
    score << "L    W\n" << flush;
    if(!score) {
        cerr << "Could not record the game in scoreboard.chs.\n";
        return 1;
    }

    if(!conn.sendLine("WELCOME " + ChessBoard::colorName(guestColor))){
      return 1;
    }

    cout << "\nScoreboard\n" << hostText << hostScore << "\n" << guestText << guestScore << "\n";

    if(!conn.sendLine(hostText) || !conn.sendLine(hostScore) || !conn.sendLine(guestText) || !conn.sendLine(guestScore)) { 
        return 1; 
    }

    NetGame game(conn, hostColor);
    NetGame::Result result = game.run();

    // write the result (pmyers)
    // ref: https://en.cppreference.com/w/cpp/io/basic_ostream/seekp
    score.seekp(spot);
    switch (result) {
        case NetGame::LEFT: {
            score << "L    W";
            break;
        }
        case NetGame::OPPONENT_LEFT: {
            score << "W    L";
            break;
        }
        case NetGame::RESIGNED: {
            score << "R    W";
            break;
        }
        case NetGame::OPPONENT_RESIGNED: {
            score << "W    R";
            break;
        }
        case NetGame::BOTH_RESIGNED: {
            score << "D    D";
            break;
        }
    }

    score.close();
    if(!score) {
        cerr << "Could not finish writing scoreboard.chs.\n";
        return 1;
    }
    return 0;
}
