#include "terminal.hpp"

#include "game.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>

#include <ncurses.h>
#include <unistd.h>

namespace {

constexpr short accentPair = 1;

void drawLine(int row, std::string_view line)
{
    if (row < 0 || row >= LINES) {
        return;
    }

    // Leave the lower-right cell alone so writing never triggers scrolling.
    const int width = COLS - (row == LINES - 1 ? 1 : 0);
    if (width <= 0) {
        return;
    }

    const int length = std::min(width, static_cast<int>(line.size()));
    const int column = (width - length) / 2;
    mvaddnstr(row, column, line.data(), length);
}

void drawChoice(int row, std::string_view label, bool selected)
{
    if (selected) {
        attron(A_REVERSE);
    }
    drawLine(row, label);
    if (selected) {
        attroff(A_REVERSE);
    }
}

} // namespace

Terminal::Terminal()
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
        return;
    }

    screen_ = newterm(nullptr, stdout, stdin);
    if (screen_ == nullptr) {
        return;
    }

    ready_ = cbreak() == OK && noecho() == OK && keypad(stdscr, TRUE) == OK;
    if (!ready_) {
        return;
    }

    // Bound the wait for an incomplete escape sequence during active play.
    set_escdelay(25);
    curs_set(0);
    color_ = has_colors() && start_color() == OK &&
             init_pair(accentPair, COLOR_CYAN, COLOR_BLACK) == OK;
}

Terminal::~Terminal()
{
    if (screen_ != nullptr) {
        endwin();
        delscreen(screen_);
    }
}

bool Terminal::ready() const
{
    return ready_;
}

bool Terminal::gameFits() const
{
    return LINES >= Game::boardHeight + 4 && COLS >= Game::boardWidth + 4;
}

Key Terminal::readKey(int timeoutMs) const
{
    wtimeout(stdscr, timeoutMs);
    switch (getch()) {
    case KEY_UP:
    case 'k':
        return Key::Up;
    case KEY_DOWN:
    case 'j':
        return Key::Down;
    case KEY_LEFT:
    case 'a':
    case 'A':
        return Key::Left;
    case KEY_RIGHT:
    case 'd':
    case 'D':
        return Key::Right;
    case ' ':
        return Key::Serve;
    case 'r':
    case 'R':
        return Key::Restart;
    case 'p':
    case 'P':
    case '\x1b':
        return Key::Pause;
    case KEY_ENTER:
    case '\n':
    case '\r':
        return Key::Select;
    case 'q':
    case 'Q':
        return Key::Quit;
    case KEY_RESIZE:
        return Key::Resize;
    default:
        return Key::None;
    }
}

void Terminal::drawMenu(bool quitSelected) const
{
    erase();
    if (LINES < 5 || COLS < 10) {
        drawLine(0, "Resize or press Q");
    } else {
        const int top = (LINES - 5) / 2;
        if (color_) {
            attron(COLOR_PAIR(accentPair));
        }
        drawLine(top, "Brick Breaker");
        if (color_) {
            attroff(COLOR_PAIR(accentPair));
        }
        drawChoice(top + 2, "New Game", !quitSelected);
        drawChoice(top + 3, "Quit", quitSelected);
        drawLine(top + 4, "Up/Down | Enter | Q");
    }
    refresh();
}

void Terminal::drawGame(const GameView& game, bool paused) const
{
    erase();
    std::string hud = "Level: " + std::to_string(game.level) + "/" +
                      std::to_string(Game::levelCount) + "   Score: " +
                      std::to_string(game.score) + "   Lives: " + std::to_string(game.lives);
    if (paused || game.phase == GamePhase::Won || game.phase == GamePhase::Lost) {
        const int top = std::max(0, (LINES - 4) / 2);
        const char* title = paused ? "Paused" :
                            game.phase == GamePhase::Won ? "All levels cleared" : "Game over";
        drawLine(top, title);
        drawLine(top + 1, paused ? "P/Esc: resume" : hud);
        drawLine(top + 2, "R: restart | Enter: menu | Q: quit");
        if (paused) {
            drawLine(top + 3, hud);
        }
        refresh();
        return;
    }

    if (!gameFits()) {
        drawLine(0, "Resize to 64 x 24");
        drawLine(1, "Enter: menu | Q: quit");
        refresh();
        return;
    }

    const int top = (LINES - Game::boardHeight - 2) / 2 + 1;
    const int left = (COLS - Game::boardWidth) / 2;
    const int bottom = top + Game::boardHeight - 1;
    const int right = left + Game::boardWidth - 1;

    if (game.phase == GamePhase::AwaitingServe) {
        hud += "   Space to serve";
    }
    drawLine(top - 1, hud);

    if (color_) {
        attron(COLOR_PAIR(accentPair));
    }
    mvhline(top, left + 1, '-', Game::boardWidth - 2);
    mvhline(bottom, left + 1, '-', Game::boardWidth - 2);
    mvvline(top + 1, left, '|', Game::boardHeight - 2);
    mvvline(top + 1, right, '|', Game::boardHeight - 2);
    mvaddch(top, left, '+');
    mvaddch(top, right, '+');
    mvaddch(bottom, left, '+');
    mvaddch(bottom, right, '+');

    for (int index = 0; index < Game::brickCount; ++index) {
        if (game.hasBrick(index)) {
            mvhline(top + Game::brickRow(index), left + Game::brickColumn(index), '#',
                    Game::brickWidth);
        }
    }

    mvhline(top + Game::paddleRow, left + game.paddleLeft, '=', Game::paddleWidth);
    if (color_) {
        attroff(COLOR_PAIR(accentPair));
    }
    mvaddch(top + game.ballRow, left + game.ballColumn, 'o');
    drawLine(bottom + 1, "Left/Right or A/D | P/Esc: pause | Enter: menu | Q: quit");
    refresh();
}
