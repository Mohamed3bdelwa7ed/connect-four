# Connect Four - University Computer Graphics Project

Extended Connect Four built with C++17, traditional OpenGL (fixed
function), GLUT/FreeGLUT and GLU. It extends the original two-player
implementation with AI opponents, the Pop Out variant, undo/redo/replay,
save/load, a best-of-3 match system with a turn timer, animated 2D
graphics and a 3D bonus view.

## Files

| File | Purpose |
|---|---|
| `main.cpp` | Entry point, OpenGL/GLUT initialization, callbacks |
| `Game.h` / `Game.cpp` | Board, rules, Pop Out, undo/redo, replay, save/load, match, timer |
| `AI.h` / `AI.cpp` | Three AI difficulty levels, minimax + alpha-beta, iterative deepening, Zobrist hashing, transposition table, solver hints |
| `Graphics.h` / `Graphics.cpp` | 2D and 3D rendering, animations, UI text, mouse/keyboard input, window resizing |
| `test_logic.cpp` | Headless test suite for the game logic and AI (not part of the game build) |

Runtime DLLs in this folder: `libfreeglut.dll`, `libgcc_s_seh-1.dll`,
`libstdc++-6.dll`, `libwinpthread-1.dll`.

## Build (Windows, MinGW-w64 / MSYS2)

From the VS Code terminal in the project folder:

```powershell
g++ -std=c++17 main.cpp Game.cpp AI.cpp Graphics.cpp `
    -o connect_four.exe -lfreeglut -lopengl32 -lglu32
```

Or in two steps:

```powershell
g++ -std=c++17 -c main.cpp Game.cpp AI.cpp Graphics.cpp
g++ main.o Game.o AI.o Graphics.o -o connect_four.exe -lfreeglut -lopengl32 -lglu32
```

Linker libraries: **freeglut** (`-lfreeglut`), **OpenGL** (`-lopengl32`),
**GLU** (`-lglu32`). C++17 is required (the AI uses `<thread>`,
`<mutex>`, `<atomic>`, `<chrono>`).

### One-time environment fix (already applied on this machine)

The active MinGW toolchain (`C:\msys64\mingw64`) was missing the
FreeGLUT development files. They were copied from the `ucrt64`
installation:

- `include\GL\glut.h`, `include\GL\freeglut*.h`
- `lib\libfreeglut.a`, `lib\libfreeglut.dll.a`
- `bin\libfreeglut.dll` (only needed if you run from that environment)

If you build on a machine where this was not done, install FreeGLUT for
MinGW or copy those files the same way.

## Run

```powershell
.\connect_four.exe
```

On startup the game shows a **Game Setup** screen: choose Player vs
Player or Player vs Computer, the AI difficulty (only shown for Player
vs Computer), and the Standard or Pop Out variant, then press
**START GAME** (or Space). There are no keyboard shortcuts for mode or
difficulty any more; everything is chosen with the mouse on that screen.

## Running from the repository (no compiler needed)

Team members do **not** need MinGW, GLUT, or any development tools to
play. The repository tracks the prebuilt `connect_four.exe` together
with all runtime DLLs it needs:

- `connect_four.exe`
- `libfreeglut.dll`
- `libgcc_s_seh-1.dll`
- `libstdc++-6.dll`
- `libwinpthread-1.dll`

To run the game:

1. Clone the repository: `git clone <repo-url>`
2. Open the cloned folder in Windows Explorer or a terminal.
3. Double-click `connect_four.exe` (or run `.\connect_four.exe`).

The executable and the DLLs must stay in the same folder. This works on
any 64-bit Windows system; no installation of MinGW, FreeGLUT, or any
other library is required. Only rebuild from source (instructions
above) if you change the code or build on a different platform.

## Headless tests (optional)

```powershell
g++ -std=c++17 test_logic.cpp Game.cpp AI.cpp -o tests.exe
.\tests.exe
```

The suite covers placement, gravity/bounce state, full-column rejection,
all win directions, draw detection, Pop Out rules, undo/redo, replay,
save/load validation, best-of-3 match flow, the turn timer, all three AI
levels and the solver hints.

## Controls

| Key | Action |
|---|---|
| Left / Right | Select column |
| Space / Down | Drop disc |
| Mouse | Hover over a column, click to drop |
| Setup screen | Click mode / AI difficulty / variant, then START GAME |
| H | Solver hint (WIN / LOSE / ? above columns) |
| V | Select Standard / Pop Out variant (before the round starts) |
| O | Pop out the bottom disc of the selected column (Pop Out variant) |
| U | Undo |
| Y | Redo |
| J | Enter / exit replay mode |
| [ / ] | Previous / next replay step |
| S / L | Save / load game (`connect4_save.txt`) |
| P | Pause / resume |
| R | Restart round (keeps the match score; starts a new match after the match ends) |
| G | Switch 2D / 3D view |
| A / D | Rotate the 3D camera |
| Back to Setup (top-right button) | Return to the setup screen; START GAME begins a fresh match with the new settings |
| ESC | Exit |

## Game rules implemented

- Setup screen on startup: game mode, AI difficulty (CPU mode only) and
  variant are chosen with the mouse, then START GAME applies them.
- In-game sidebar shows only Mode, AI level (CPU mode), Time, Match and
  Round. The best-score note appears on the final match results screen.
- 6x7 board, red (player 1) and yellow (player 2), alternating turns.
- Discs fall to the lowest free cell; full columns are rejected.
- Wins: horizontal, vertical, both diagonals. Draw when the board fills.
- Best-of-3 match: first to two round wins; the starting player
  alternates each round; the match ends after three rounds at the latest.
- Turn timer: 15 seconds per turn with a visible countdown; running out
  of time forfeits the current round. The timer pauses with the game and
  does not run for the computer's turn.
- Pop Out variant: a player may remove their own bottom disc (O key);
  discs above fall down. Both players' win conditions are rechecked
  after every pop. If a pop somehow gave both players a four, player 1
  (red) wins the tie - the check runs for red first. (In practice a pop
  can only help one side, so the tie case is unreachable.)
- Undo/redo covers both drops and pops; a new move clears the redo
  stack. Replay steps through the recorded move history. Save/load uses
  a plain text file with full validation.
- Scores are plain runtime variables (no database, no leaderboard).

## AI

One AI system, three levels, chosen on the setup screen (the AI
difficulty options only appear when Player vs Computer is selected):

1. **Random** - a random valid column (never a full one).
2. **Win/Block** - takes an immediate win, blocks the opponent's
   immediate win, otherwise prefers center columns.
3. **Deep Search** - minimax with alpha-beta pruning, iterative
   deepening up to depth 8, a 2-second time budget, center-first move
   ordering, Zobrist hashing (board + side to move + variant) and a
   transposition table storing depth, score, best move and bound type.
   The heuristic scores every group of four cells in all four
   directions. The search runs on a background thread so the interface
   keeps rendering; live statistics (depth, nodes, evaluation,
   evaluation bar) are shown in the sidebar, but only in Deep Search
   mode.

The solver hint (H) classifies every legal column as WIN, LOSE or
unclear. Only results the search actually establishes get a win/lose
label; it never plays a move automatically.

## 3D bonus view

G switches to a 3D view drawn with solid shapes: the board is a blue
scaled cube, hole rims are tori and discs are flattened spheres, with
depth testing and a perspective camera. A/D orbit the camera smoothly.
The game logic stays on the same 6x7 array; mouse clicks are converted
with unprojection and ray-plane intersection, so the mouse works in
both views.
