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
New Game currently opens an empty game screen. Press Enter to return to
the menu. Press Q or Ctrl-C to exit from either screen.
