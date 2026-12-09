# Brick Breaker

A terminal arcade game for macOS and Linux, built with C++17 and ncurses.

## Install from a release

Once the first stable [GitHub Release](https://github.com/Abinsanth/brick-breaker-game/releases) is published:

```sh
curl -fsSL https://raw.githubusercontent.com/Abinsanth/brick-breaker-game/main/install.sh | sh
~/.local/bin/brick-breaker
```

The installer checks the binary's SHA-256 and puts it in `~/.local/bin`.
It leaves your shell configuration alone. To select a version or install
directory, pass `BRICK_BREAKER_VERSION=v1.2.3` or
`BRICK_BREAKER_INSTALL_DIR=/path/to/bin` to the `sh` command.

Release builds target macOS 15 on Apple Silicon and Intel, and Ubuntu 22.04
on x86-64 and ARM64. Linux binaries need compatible glibc, libstdc++, and
ncurses runtime libraries. See the Actions build logs for the linked
libraries. For other Linux distributions, use a compatible binary or build
from source. The same release page offers direct binary downloads and
checksums.

## Build and run from source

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
