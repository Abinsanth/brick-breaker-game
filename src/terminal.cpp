#include "terminal.hpp"

#include <algorithm>
#include <cstdio>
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

    curs_set(0);
    wtimeout(stdscr, 100);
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

Key Terminal::readKey() const
{
    switch (getch()) {
    case KEY_UP:
    case 'k':
        return Key::Up;
    case KEY_DOWN:
    case 'j':
        return Key::Down;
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

void Terminal::drawGameScreen() const
{
    erase();
    if (LINES < 4 || COLS < 20) {
        drawLine(0, "Resize or press Q");
    } else {
        const int top = (LINES - 4) / 2;
        drawLine(top, "New Game");
        drawLine(top + 2, "Enter to return to menu");
        drawLine(top + 3, "Q to quit");
    }
    refresh();
}
