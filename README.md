# Cat Breakout (C++ + raylib)

A simple Breakout-style Pong game written in beginner-friendly **C++17** using **raylib** for a C++ programming intro class.

## Features
- **Simple Gray Cat Paddle**: Drawn with raylib shapes — rounded gray body, paws, pointed gray ears with pink inner triangles, whiskers, pink nose, ball-tracking eyes, and a gently wagging tail.
- **5 Levels of Difficulty** (selectable on the menu with keys `1`–`5` or by clicking, and playable in order from Level 1 to Level 5):
  1. **Level 1 — Kitten Nap (Easy)**: Wide paddle (`144px`), slow ball (`310`), 3 rows of 1-hit bricks.
  2. **Level 2 — Curious Cat (Normal)**: `126px` paddle, `365` ball speed, 4 rows with 2-hit bricks.
  3. **Level 3 — Alley Prowler (Medium)**: `110px` paddle, `425` ball speed, 5-row arched brick wall.
  4. **Level 4 — Night Hunter (Hard)**: `96px` paddle, `485` ball speed, 6 rows including 3-hit bricks.
  5. **Level 5 — Laser Chase (Expert)**: `82px` paddle, `550` base ball speed, 6 dense rows, and speed-ups on broken bricks.

## Controls
- **Move Paddle**: Mouse, `Left`/`Right` Arrow keys, or `A`/`D`
- **Launch Ball / Start**: `Space` or Left Click (`Enter` also starts from menus)
- **Choose Level (Menu / Game Over)**: Keys `1`–`5` or click a level box
- **Pause / Resume**: `P`
- **Return to Level Menu**: `M`

---

## How to Build & Run on Windows

### Option A: CMake (Visual Studio or VS Code + MinGW)
If you have CMake installed, `CMakeLists.txt` uses your installed `raylib` if present, or automatically fetches `raylib 5.5` if not:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Then run the generated executable (`build\Release\cat_breakout.exe` for Visual Studio, or `build\cat_breakout.exe` for MinGW/Ninja).

### Option B: Direct MinGW `g++` (if raylib is already installed)
Example command if raylib headers/libs are in `C:\raylib`:

```powershell
g++ main.cpp -o cat_breakout.exe -std=c++17 -O2 -I C:\raylib\include -L C:\raylib\lib -lraylib -lopengl32 -lgdi32 -lwinmm
.\cat_breakout.exe
```

### Option C: Visual Studio (IDE)
1. Open **Visual Studio** -> **Open a local folder** -> select `cat-breakout-cpp`.
2. Visual Studio will detect `CMakeLists.txt` automatically.
3. Select `cat_breakout.exe` as the startup target and click **Run (F5)**.
