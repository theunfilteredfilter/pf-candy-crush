# Candy Crush (C++ / SFML 3)

A match-three puzzle game built in C++ using **SFML 3.0.2** for **CS1002 Programming Fundamentals (Fall 2026)** at the National University of Computer and Emerging Sciences (FAST-NUCES), Lahore.

## Team Members

| Name | Roll Number |
| :--- | :--- |
| Saim | 26L-2631 |
| Ubaid | 26L-2501 |
| Rayan | 26L-2514 |

## Features

* **File-Driven Levels:** Loads board dimensions, move limit, target score, and the initial $8 \times 8$ candy layout from `level.txt` (with graceful on-screen error handling if the file is missing).
* **Match-3 & Cascade Chains:** Detects horizontal and vertical matches of 3, 4, or 5 candies as well as L- and T-shaped intersections, awards 10 points per cleared candy, drops remaining candies via column gravity, and refills empty cells with automatic chain reactions.
* **Save & Continue:** Press `Esc` during gameplay to save the current score, moves left, target, and board state to `savegame.txt` and resume later via `Continue`. Finished games automatically clear the save file.
* **Smart Hint & Auto-Shuffle (Bonus):** Highlights a valid swap in gold if no move is made for 5 seconds (300 frames) and automatically reshuffles the board with a `"Shuffling..."` notice whenever no valid moves remain.

## Controls

| Screen / State | Input | Action |
| :--- | :--- | :--- |
| **Main Menu** | `Up` / `Down` Arrow Keys | Navigate between **New Game**, **Continue**, and **Exit** |
| **Main Menu** | `Enter` | Confirm the highlighted menu option |
| **Playing** | `Left Mouse Click` | Select a candy (white ring); click an adjacent candy (up, down, left, right) to swap |
| **Playing** | `Esc` | Save current progress to `savegame.txt` and return to the Main Menu |
| **Win / Game Over** | `Enter` | Return to the Main Menu |
| **Any Screen** | Window `X` Button | Close the game window |

## How to Run the Game

### Prerequisites

* **Visual Studio 2022** (or any C++17+ compiler configured for SFML 3)
* **SFML 3.0.2** (64-bit)

### Steps

1. **Clone the repository:**
   ```bash
   git clone https://github.com/theunfilteredfilter/pf-candy-crush.git
   cd pf-candy-crush
   ```

2. **Open in Visual Studio:**
   * Open the `.sln` file in Visual Studio.
   * Ensure the project is set to **x64** and configured with your **SFML 3.0.2** `include` and `lib` directories (linking `sfml-graphics`, `sfml-window`, and `sfml-system`).

3. **Verify Runtime Files:**
   * Make sure `level.txt` is placed in the same directory as the compiled executable (or the project working directory when running from Visual Studio).
   * Ensure the SFML 3 `.dll` files are accessible in the executable directory or your system `PATH`.
   * *(Optional)* Place `arial.ttf` or `font.ttf` in the project folder; on Windows, the game automatically falls back to built-in system fonts (`C:/Windows/Fonts/arial.ttf`).

4. **Build and Run:**
   * Press `Ctrl + F5` (or click **Local Windows Debugger**) to build and launch the game.

## Screenshot

![Candy Crush Gameplay](screenshot.png)

*Active gameplay showing the top HUD (Score, Moves Left, Target Score, and progress bar) above the $8 \times 8$ candy board.*