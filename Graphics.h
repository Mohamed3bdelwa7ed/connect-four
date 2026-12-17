#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "Game.h" 

const int W = 1000, H = 800;

const float CELL = 88.0f, LEFT = 192.0f, BOTTOM = 105.0f;
const float RIGHT = LEFT + COLS * CELL, TOP = BOTTOM + ROWS * CELL;
const float RADIUS = 33.0f;

extern int winWidth, winHeight;
extern int use3D;            
extern float camAngle;       
extern int paused;           
extern float pulse;          
extern char statusMsg[80];   
extern int statusTimer;      
extern int hintLabels[COLS]; 
extern int hintActive;

extern int animating;
extern int animRow, animCol, animPlayer;
extern float animY, animVel;
extern int bounceCount;

extern int popAnimating;
extern int popCol;
extern float popShift;       

extern int gameStarted;      
extern int setupMode;        
extern int setupVariant;     

void Display();
void Timer(int value);
void Keyboard(unsigned char key, int x, int y);
void SpecialKey(int key, int x, int y);
void Mouse(int button, int mouseState, int x, int y);
void MouseMove(int x, int y);
void Reshape(int width, int height);

void SetStatus(const char* fmt, ...);
void StartDropAnim(int col);
void StartPopAnim(int col);
void SetStatusSafe(const char* msg);

void WindowToWorld(int mx, int my, float& wx, float& wy);

#endif 
