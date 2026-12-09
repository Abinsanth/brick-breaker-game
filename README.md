# Brick Breaker

A terminal arcade game for macOS and Linux, built with C++17 and ncurses.

## Build and run

On macOS, use the Xcode Command Line Tools and system ncurses. On Linux,
install a C++17 compiler, Make, and your distribution's ncurses development
package.

```sh
make -j1
./build/brick-breaker
```

Use the arrow keys or J/K to choose a menu item, and Enter to select it.
New Game opens a playfield that needs a terminal at least 64 columns wide
and 24 rows tall. Use Left/Right or A/D to move the paddle and Space to
serve. Each brick is worth 10 points. You start with three lives and lose
one per miss. Clear all three levels to win. The ball moves faster in each
level, and your score and remaining lives carry over.

Press P or Escape to pause or resume. Press R from the pause, win, or
game-over screen to start a fresh run. Enter returns to the menu, and Q or
Ctrl-C exits. An undersized terminal suspends play until it fits again.
If you paused manually, the game stays paused after resizing.
