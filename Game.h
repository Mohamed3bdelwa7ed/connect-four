#ifndef GAME_H
#define GAME_H

const int ROWS = 6, COLS = 7;

typedef int Board[ROWS][COLS];

enum GameState { STATE_PLAYING = 1, STATE_FINISHED = 2 };

enum GameMode { MODE_PVP = 0, MODE_PVC = 1 };

enum GameVariant { VARIANT_STANDARD = 0, VARIANT_POP_OUT = 1 };

enum MoveType { MOVE_DROP = 0, MOVE_POP_OUT = 1 };

struct Move {
    MoveType type;
    int col;         
    int row;         
    int who;         
    int popped;      
    int prevWinner;      
    int prevMovesDone;   
    int prevPlayer;      
    int prevSelCol;      
};

struct GameData {
    Board board;
    int state;            
    int player;           
    int winner;           
    int movesDone;        
    int totalMoves;       
    int selectedCol;
    int mode;             
    int variant;          
    int roundNumber;      
    int roundWins[3];     
    int roundDraws;       
    int starter;          
    int matchOver;        
    int matchWinner;      
    int timeLeftMs;       
};

extern GameData G;

extern Move history[ROWS * COLS * 4];
extern int historyCount;
extern Move redoStack[ROWS * COLS * 4];
extern int redoCount;

extern int replayActive;
extern int replayPos;          
extern Board replayBoard;      

void GameInit();            
void StartMatch();         
void ResetRound();          
void ContinueAfterRound();  

int DropPiece(int col);          

void ApplyDropCompleted(int col);

int PopOut(int col);             
int CanDrop(int col);
int CanPop(int col);
int LandingRow(int col);         

void Undo();
void Redo();

int CheckWinFull(int outR[4], int outC[4]); 
int CheckWinFor(int who, int outR[4], int outC[4]); 
int CheckWinAt(int row, int col, int who);    

void EnterReplay();
void ExitReplay();
void ReplayStep(int dir);
void BuildReplayBoard(int pos);

int SaveGame(const char* path);
int LoadGame(const char* path);

void TickTimer(int ms);

#endif 
