#include <iostream>
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <cctype>
#include <algorithm>
#include "chess.h"

using namespace std;

ChessBoard::ChessBoard() : currentTurn(0) {

    // Black starts at the top (ranks 7-8) and white at the bottom (ranks 1-2), like a real board.
    // initialize pieces
    // 11/10/2026 updated to remove the value (pmyers)
    Piece RookB = {1, 'R'};
    Piece KnightB = {1, 'N'};
    Piece BishopB = {1, 'B'};
    Piece QueenB = {1, 'Q'};
    Piece KingB = {1, 'K'};
    Piece PawnB = {1, 'P'};

    Piece RookW = {0, 'R'};
    Piece KnightW = {0, 'N'};
    Piece BishopW = {0, 'B'};
    Piece QueenW = {0, 'Q'};
    Piece KingW = {0, 'K'};
    Piece PawnW = {0, 'P'};

    // One cell of the board. no piece pointer on init (pmyers)
    Cell cell = {0, 0, nullptr};
    
    vector<Cell> boardRow; // a row of cells is a row of the board (pmyers)

    for(int i = 0; i < 8; i++) { // 8 x 8 rows and columns for chess board (pmyers)
        for(int j = 0; j < 8; j++) {
            cell.col = j;
            cell.row = i;
            boardRow.push_back(cell); // cell's values are overwritten and board is created on contructor call (pmyers)
        }    

        board.push_back(boardRow);
        boardRow.clear(); boardRow.shrink_to_fit(); // housekeeping for memory alloc (pmyers)
    }

    // add pieces to piece vector, fixed the 500 pushbacks (pmyers)
    pieces = {QueenB, KingB, RookB, RookB, KnightB, KnightB, BishopB, BishopB, 
	      QueenW, KingW, RookW, RookW, KnightW, KnightW, BishopW, BishopW};
    
    pieces.insert(pieces.end(), 8, PawnB);   // 16-23 black pawns (pmyers)
    pieces.insert(pieces.end(), 8, PawnW);   // 24-31 white pawns (pmyers)

    board[0][0].pieceOccupied = &pieces[2]; //RookB
    board[0][1].pieceOccupied = &pieces[4]; //KnightB
    board[0][2].pieceOccupied = &pieces[6]; //BishopB
    board[0][3].pieceOccupied = &pieces[0]; //QueenB
    board[0][4].pieceOccupied = &pieces[1]; //KingB
    board[0][5].pieceOccupied = &pieces[7]; //BishopB
    board[0][6].pieceOccupied = &pieces[5]; //KnightB
    board[0][7].pieceOccupied = &pieces[3]; //RookB

    for(int i = 0; i < 8; i++) board[1][i].pieceOccupied = &pieces[i + 16]; //8 times PawnB

    board[7][0].pieceOccupied = &pieces[10];
    board[7][1].pieceOccupied = &pieces[12];
    board[7][2].pieceOccupied = &pieces[14];
    board[7][3].pieceOccupied = &pieces[8];
    board[7][4].pieceOccupied = &pieces[9];
    board[7][5].pieceOccupied = &pieces[15];
    board[7][6].pieceOccupied = &pieces[13];
    board[7][7].pieceOccupied = &pieces[11];

    for(int i = 0; i < 8; i++) board[6][i].pieceOccupied= &pieces[i + 24];
}

void ChessBoard::display() {
	// https://stackoverflow.com/questions/4053837/colorizing-text-in-the-console-with-c (pmyers)
	// switched from octal to hex for simplicity (pmyers)
	const string reset = "\x1B[0m"; // Default terminal colors
    const string light = "\x1B[48;2;238;216;180m"; // Light squares
    const string dark  = "\x1B[48;2;170;125;85m"; // Dark squares
    const string black = "\x1B[97;40m"; // Black pieces: dark box, light letter
    const string white = "\x1B[30;107m"; // White pieces: light box, dark letter

	cout << "\n      A    B    C    D    E    F    G    H\n";

    for (int row = 0; row < 8; row++) {
        for (int line = 0; line < 3; line++) {
            if (line == 1)
                cout << " " << 8 - row << "  ";
            else
                cout << "    ";
            for (int col = 0; col < 8; col++) {
                cout << ((row + col) % 2 == 0 ? light : dark);
                Cell square = board[row][col];
                if (line == 1 && square.pieceOccupied != nullptr) {
                    cout << " ";
                    cout << (square.pieceOccupied->color == 0 ? white : black);
                    cout << " " << square.pieceOccupied->type << " ";
                    cout << ((row + col) % 2 == 0 ? light : dark);
                    cout << " ";
                } else {
                    cout << "     ";
                }
            }
            cout << reset;
            if (line == 1)
                cout << "  " << 8 - row;
            cout << '\n';
        }
    }

    cout << "      A    B    C    D    E    F    G    H\n\n";
    //cout << "\033[31mThis text is red.\033[0m";
}

int ChessBoard::stringToMove(string &move) {
    //examples: e4, Nf3, Rce3, R6c4
    int output = 0;

    if(move.length() == 2) {
        // pawn move
        if(move[0] == 'a' || move[0] == 'A') output += 10;
        else if(move[0] == 'b' || move[0] == 'B') output += 20;
        else if(move[0] == 'c' || move[0] == 'C') output += 30;
        else if(move[0] == 'd' || move[0] == 'D') output += 40;
        else if(move[0] == 'e' || move[0] == 'E') output += 50;
        else if(move[0] == 'f' || move[0] == 'F') output += 60;
        else if(move[0] == 'g' || move[0] == 'G') output += 70;
        else if(move[0] == 'h' || move[0] == 'H') output += 80;
        
        output += (move[1] - '0');

        //cout << ", done: output = " << output << endl;

        return output;
    }
    else if(move.length() == 3) {
        // regular move
        if(move[1] == 'a' || move[1] == 'A') output += 10;
        else if(move[1] == 'b' || move[1] == 'B') output += 20;
        else if(move[1] == 'c' || move[1] == 'C') output += 30;
        else if(move[1] == 'd' || move[1] == 'D') output += 40;
        else if(move[1] == 'e' || move[1] == 'E') output += 50;
        else if(move[1] == 'f' || move[1] == 'F') output += 60;
        else if(move[1] == 'g' || move[1] == 'G') output += 70;
        else if(move[1] == 'h' || move[1] == 'H') output += 80;
        
        output += (move[2] - '0');
        
        return output;

    }
    else if(move.length() == 4) {
        //regular move with extra stuff

        if(move[2] == 'a' || move[2] == 'A') output += 10;
        else if(move[2] == 'b' || move[2] == 'B') output += 20;
        else if(move[2] == 'c' || move[2] == 'C') output += 30;
        else if(move[2] == 'd' || move[2] == 'D') output += 40;
        else if(move[2] == 'e' || move[2] == 'E') output += 50;
        else if(move[2] == 'f' || move[2] == 'F') output += 60;
        else if(move[2] == 'g' || move[2] == 'G') output += 70;
        else if(move[2] == 'h' || move[2] == 'H') output += 80;
        
        output += (move[3] - '0');
        
        return output;
    }

    return output;
}

// ---- helpers for the network layer ----

int ChessBoard::sideToMove() const {
    return currentTurn;
}

string ChessBoard::colorName(int color) {
    if(color == 0) return "white";
    return "black";
}

// "e2" -> row 6, col 4. Row 0 is rank 8 and col 0 is file a, the same as display().
// Lowercase letters only, so text that crosses the network has exactly one spelling.
bool ChessBoard::parseSquare(const string &square, int &row, int &col) {
    if(square.length() != 2) return false;
    if(square[0] < 'a' || square[0] > 'h') return false;
    if(square[1] < '1' || square[1] > '8') return false;

    col = square[0] - 'a';
    row = 8 - (square[1] - '0');
    return true;
}

// "e2e4" -> from (row 6, col 4) to (row 4, col 4)
bool ChessBoard::parseMove(const string &move, int &fromRow, int &fromCol, int &toRow, int &toCol) {
    if(move.length() != 4) return false;
    return parseSquare(move.substr(0, 2), fromRow, fromCol) && parseSquare(move.substr(2, 2), toRow, toCol);
}

// ---- rules ----
// Both players' programs run this same code, so a move one side accepts the other side accepts too.
// When the rules get stronger (blocking, pawn moves, check...) this is the only place to change;
// the network protocol does not care what the rules are.

// Can the piece on 'from' reach (row, col)? Shape rules only, nothing is moved.
bool ChessBoard::pieceCanReach(const Cell &from, int row, int col) const {
    const Piece *target = board[row][col].pieceOccupied;

    // can't capture your own piece; kings are never captured (checkmate isn't implemented yet)
    if(target != nullptr && (target->color == from.pieceOccupied->color || target->type == 'K')) return false;

    int dRow = abs(from.row - row);
    int dCol = abs(from.col - col);

    switch(from.pieceOccupied->type) {
        case 'Q': {
        if (dRow != 0 && dCol != 0 && dRow != dCol) return false;
        int rowStep = 0;
        int colStep = 0;

        if (row > from.row) rowStep = 1; 
        else if (row < from.row) rowStep = -1;
        if (col > from.col) colStep = 1;
        else if (col < from.col) colStep = -1;

        int checkRow = from.row + rowStep;
        int checkCol = from.col + colStep;
        //check squares between the rook and the destiantion
        while (checkRow != row || checkCol != col) {
            if (board[checkRow][checkCol].pieceOccupied != nullptr) {
                return false; //path is blocked
            }
            checkRow += rowStep;
            checkCol += colStep;
        }
        return true;
    }
        case 'R': {
        if (dRow != 0 && dCol != 0) return false;
        
        int rowStep = 0;
        int colStep = 0;

        if (row > from.row) rowStep = 1; 
        else if (row < from.row) rowStep = -1;
        if (col > from.col) colStep = 1;
        else if (col < from.col) colStep = -1;

        int checkRow = from.row + rowStep;
        int checkCol = from.col + colStep;
        //check squares between the rook and the destiantion
        while (checkRow != row || checkCol != col) {
            if (board[checkRow][checkCol].pieceOccupied != nullptr) {
                return false; //path is blocked
            }
            checkRow += rowStep;
            checkCol += colStep;
        }
        return true;
    }
        case 'B': {

        if (dRow != dCol) return false;
        int rowStep = 0;
        int colStep = 0;

        if (row > from.row) rowStep = 1; 
        else if (row < from.row) rowStep = -1;
        if (col > from.col) colStep = 1;
        else if (col < from.col) colStep = -1;

        int checkRow = from.row + rowStep;
        int checkCol = from.col + colStep;
        //check squares between the rook and the destiantion
        while (checkRow != row || checkCol != col) {
            if (board[checkRow][checkCol].pieceOccupied != nullptr) {
                return false; //path is blocked
            }
            checkRow += rowStep;
            checkCol += colStep;
        }
        return true;
    }

        case 'N': return (dRow == 1 && dCol == 2) || (dRow == 2 && dCol == 1);
        case 'P': 
        int direction;
        int startRow;

        if(from.pieceOccupied->color == 0) { // white
            direction = -1; // white pawns move up the board (decreasing row)
            startRow = 6; // white pawns start on row 6 
        } else {
            direction = 1; 
            startRow = 1; 
        }

        //move forward one square
        if (col == from.col && row == from.row + direction && target == nullptr) {
            return true;
        }
        //move forward two squares from starting position
        if (col == from.col && row == from.row + 2 * direction && from.row == startRow && target == nullptr) {
            // Check if the square in between is empty
            int intermediateRow = from.row + direction;
            if (board[intermediateRow][from.col].pieceOccupied == nullptr) {
                return true;
            }
        }
            if (row == from.row + direction && target != nullptr && target->color != from.pieceOccupied->color) {
                return true; //capture diagonally
            }
            return false; //all other pawn moves are illegal
        case 'K': return dRow <= 1 && dCol <= 1;
    }
    //check for pieeces that block the path of others
        int rowStep = 0;
        int colStep = 0;

        
        if (row > from.row) rowStep = 1; 
        else if (row < from.row) rowStep = -1;

        if (col > from.col) colStep = 1;
        else if (col < from.col) colStep = -1;
        
        int checkRow = from.row + rowStep;
        int checkCol = from.col + colStep;
        while (checkRow != row || checkCol != col) {
            if (board[checkRow][checkCol].pieceOccupied != nullptr) {
                return false; //path is blocked
            }
            checkRow += rowStep;
            checkCol += colStep;
        }
        return true;
}


void ChessBoard::applyMove(Cell &from, int row, int col) {
    board[row][col].pieceOccupied = from.pieceOccupied;
    from.pieceOccupied = nullptr;
}

// Checks a move for 'color' without making it.
bool ChessBoard::isLegalMove(int fromRow, int fromCol, int toRow, int toCol, int color, string &error) const {
    if(fromRow < 0 || fromRow >= 8 || fromCol < 0 || fromCol >= 8 ||
       toRow < 0 || toRow >= 8 || toCol < 0 || toCol >= 8) {
        error = "that square is off the board";
        return false;
    }
    if(color != currentTurn) {
        error = "it is not that player's turn";
        return false;
    }

    const Cell &from = board[fromRow][fromCol];
    if(from.pieceOccupied == nullptr) {
        error = "there is no piece on that square";
        return false;
    }
    if(from.pieceOccupied->color != color) {
        error = "that piece belongs to the other player";
        return false;
    }
    if(fromRow == toRow && fromCol == toCol) {
        error = "the piece has to move";
        return false;
    }
    if(!pieceCanReach(from, toRow, toCol)) {
        error = "that piece cannot move there";
        return false;
    }
    return true;
}

// Checks a move, makes it, and passes the turn. Returns false (and changes nothing) if it is refused.
bool ChessBoard::tryMove(int fromRow, int fromCol, int toRow, int toCol, int color, string &error) {
    if(!isLegalMove(fromRow, fromCol, toRow, toCol, color, error)) return false;

    applyMove(board[fromRow][fromCol], toRow, toCol);
    currentTurn = 1 - currentTurn;
    return true;
}

void ChessBoard::play() {
    (*this).welcome();
    (*this).display();

    char input;
    string moveInput, turn, error;
    int moveInt, toRank, toFile, fromRank, fromFile;
    bool gameStatus = true;
    while(gameStatus) {

        if(currentTurn == 0) turn = "White";
        else turn = "Black";

        cout << turn << ", what would you like to do? ";
        cin >> input;
        if(!cin) return;   // keyboard closed (Ctrl-D): stop instead of looping forever

        switch(input) {
            case 'q':
                cout << "Thank you for playing!";
                return;
            case 'c':
                (*this).welcome();
                continue;
            case 'm':
                //ask which piece to move
                cout << "Enter the cell of the piece you'd like to move: ";
                cin >> moveInput;

                moveInt = stringToMove(moveInput);
                fromRank = 8 - (moveInt % 10);
                fromFile = (moveInt / 10) - 1;

                cout << "Enter your move in chess notation: ";
                cin >> moveInput;

                //code to check if the string is valid

                //convert string to move
                moveInt = stringToMove(moveInput);
                toRank = 8 - (moveInt % 10);
                toFile = (moveInt / 10) - 1;
                if (fromRank < 0 || fromRank >= 8 || fromFile < 0 || fromFile >= 8 || toRank < 0 || toRank >= 8 || toFile < 0 || toFile >= 8) {
                    cout << "Invalid square. Use a1 through h8.\n";
                    continue;
                }
                // tryMove checks the rules and only passes the turn when the move really happened
                if(!tryMove(fromRank, fromFile, toRank, toFile, currentTurn, error)) {
                    cout << "Illegal move: " << error << ".\n";
                    continue;
                }
                (*this).display();
                break;
        }
    }
}

void ChessBoard::checkBoard() {
    // unable to implement due to time restrictions
}

void ChessBoard::welcome() {
    cout << "Welcome to Chess! You will play with the white pieces." << endl; // fixed wrong cout (pmyers)
    cout << "Here are the commands: " << endl;
    cout << "- Press 'q' to quit!" << endl;
    cout << "- Press 'm' to move a piece, and you will be prompted for where you'd like to move your piece on the board." << endl;
    cout << "- Enter 'c' to print this list of commands. We hope you enjoy this chess experience!" << endl;
}
