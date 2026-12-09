# Brick Breaker

A terminal arcade game for macOS and Linux, built with C++17 and ncurses.

## Install from a release

Install the latest stable [GitHub Release](https://github.com/Abinsanth/brick-breaker-game/releases):

```sh
curl -fsSL https://raw.githubusercontent.com/Abinsanth/brick-breaker-game/main/install.sh | sh
```

Open a new terminal and run `brick-breaker`. The installer checks the
binary's SHA-256, installs it to `~/.local/bin`, and configures PATH for
zsh, Bash, or fish when needed. You can also run `~/.local/bin/brick-breaker`
directly in the current terminal.

Pass options as environment variables to `sh`, for example
`BRICK_BREAKER_VERSION=v0.1.0` to pin the version,
`BRICK_BREAKER_INSTALL_DIR=/path/to/bin` to use a custom directory, or
`BRICK_BREAKER_NO_MODIFY_PATH=1` to leave shell startup files alone. With
a custom directory or another shell, the installer prints the launch path.

Release builds target macOS 15 on Apple Silicon and Intel, and Ubuntu 22.04
on x86-64 and ARM64. Linux binaries need compatible glibc, libstdc++, and
ncurses runtime libraries. See the Actions build logs for the linked
libraries. For other Linux distributions, use a compatible binary or build
from source. The same release page offers direct binary downloads and
checksums.

## Command-line options

| Command | Behavior |
| --- | --- |
| `brick-breaker --help` | Show commands and game controls. |
| `brick-breaker --version` | Print the installed release version. |
| `brick-breaker --update` | Check for a newer stable release and ask for confirmation. Type `y` to install it. |
| `brick-breaker --uninstall` | Remove this installation and the PATH entries created by its installer. |

Install a release with the curl command before using `--update` or
`--uninstall`. After uninstalling, open a new terminal to reload PATH.
Source builds report `dev` unless built with `make VERSION=vMAJOR.MINOR.PATCH`.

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
and 24 rows tall. Tap Left/Right or A/D to glide the paddle a short distance,
or hold a direction to keep moving. Press Space to serve. Each brick is worth 10 points. You start with three lives and lose
one per miss. Clear all three levels to win. The ball moves faster in each
level, and your score and remaining lives carry over.

Press P or Escape to pause or resume. Press R from the pause, win, or
game-over screen to start a fresh run. Enter returns to the menu, and Q or
Ctrl-C exits. An undersized terminal suspends play until it fits again.
If you paused manually, the game stays paused after resizing.
