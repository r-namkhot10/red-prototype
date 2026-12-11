# Red Prototype

Red Prototype is a prototype game made to test a special mechanic that will be the signature of the full game. So far, 3 of the 9 planned parts are finished, and the special mechanic is not in these first 3 parts yet. The game is written in C++ with raylib.

## Features

- Attack and defeat the two enemies in the game. Defeated enemies disappear.
- Cancel your attack, as long as it hasn't hit an enemy yet and no more than 0.3 seconds have passed.
- Each enemy has its own role. For now, each one walks a fixed patrol route and repeats it over and over.
- Enemy awareness: an enemy notices you when (1) you hit it, or (2) you step into its vision cone.
- When an enemy notices you, it turns to face you and warns you before it strikes: it shakes, then flashes red.
- Enemy memory: if you stay more than 330 px away from an enemy for 3 seconds in a row, it forgets you, turns back to the direction it was facing before it noticed you, and continues its patrol.

## How to Run

Requires a C++20 compiler (tested with Visual Studio 2026). The project uses [raylib-quickstart](https://github.com/raylib-extras/raylib-quickstart), which generates the project files for you.

1. Run `build-VisualStudio2026.bat` (the first run downloads raylib automatically, so you need an internet connection)
2. Open the generated `.slnx` file
3. Press `Ctrl+F5`

## How to Play

- `Enter` - Start the game
- `W` `A` `S` `D` - Move up / left / down / right
- `J` - Attack
- `Space` - Cancel an attack
- `Q` - Quit

## Technical Highlights

- **Data-driven patrol routes:** each enemy's route is a table of steps (turn and walk, walk back to the start, face the starting direction), so a new enemy needs new data, not new code.
- **Vision cone with signed angles:** the angle to the player comes from the dot product, and the cross product tells left from right. Enemies turn at a limited speed (75 degrees per second) instead of snapping.
- **State machines:** Red's attack (windup, active, recovery) and each enemy's behavior (patrol, windup, strike, recovery, return) run as state machines.

## About This Project

I made this game to learn C++ and raylib. Claude, an AI, is my advisor on this project: I usually try to solve a problem on my own first, and when I've been stuck for a while without making progress, I ask Claude so I can learn how to solve it. Claude also advises me on building the game itself. It isn't finished yet, but I'll keep working to finish it and learn as much as I can from it.

Thank you to everyone who reads this repo, plays my game, or just happened to pass by. Thank you!

## Credits

- [raylib](https://www.raylib.com/) by Ramon Santamaria
- [raylib-quickstart](https://github.com/raylib-extras/raylib-quickstart) template by Jeffery Myers (CC0)