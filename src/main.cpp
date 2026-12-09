#include "terminal.hpp"

#include <csignal>
#include <cstdio>

namespace {

volatile std::sig_atomic_t interrupted = 0;

void handleInterrupt(int)
{
    interrupted = 1;
}

int run()
{
    Terminal terminal;
    if (!terminal.ready()) {
        return 1;
    }

    bool inGame = false;
    bool quitSelected = false;
    terminal.drawMenu(quitSelected);

    while (!interrupted) {
        const Key key = terminal.readKey();
        if (interrupted || key == Key::Quit) {
            break;
        }

        bool redraw = true;
        switch (key) {
        case Key::Up:
        case Key::Down:
            redraw = !inGame;
            if (redraw) {
                quitSelected = !quitSelected;
            }
            break;
        case Key::Select:
            if (!inGame && quitSelected) {
                return 0;
            }
            inGame = !inGame;
            break;
        case Key::Resize:
            break;
        default:
            redraw = false;
            break;
        }

        if (redraw) {
            if (inGame) {
                terminal.drawGameScreen();
            } else {
                terminal.drawMenu(quitSelected);
            }
        }
    }

    return 0;
}

} // namespace

int main()
{
    // Leave terminal restoration to the session destructor.
    struct sigaction action {};
    action.sa_handler = handleInterrupt;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, nullptr) == -1) {
        std::perror("Brick Breaker");
        return 1;
    }

    const int result = run();
    if (result != 0) {
        std::fputs("Brick Breaker needs a terminal with a supported TERM setting.\n", stderr);
    }
    return result;
}
