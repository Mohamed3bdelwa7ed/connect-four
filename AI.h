#ifndef AI_H
#define AI_H

#include "Game.h"

enum AILevel { AI_RANDOM = 1, AI_RULES = 2, AI_DEEP = 3 };

struct AIResult {
    int col;            
    int depth;          
    long long nodes;    
    int score;          
    int done;           
    int abort;          
};

struct AIStats {
    volatile int active;        
    int level;
    int depthReached;
    long long nodes;
    int score;                  
    unsigned long long ttHits;
};

extern AIStats gAIStats;
extern AIResult gAIResult;      
extern int gAIPending;          

extern int gAILastMove;         
extern int gAIHasMove;          

void AIInit(int level);
void AIRequestMove();           
void AIUpdate();                
int  AICanAct();                
void AICancelSearch();          

enum HintLabel { HINT_NONE = 0, HINT_WIN = 1, HINT_LOSE = 2, HINT_UNCLEAR = 3 };
void HintCompute(int labels[COLS]);

#endif 
