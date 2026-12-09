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
serve. A missed ball returns to the paddle for another serve. Press Enter
to return to the menu, or Q or Ctrl-C to exit. Play pauses while the
terminal is too small and resumes after you resize it.
