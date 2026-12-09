#include "cli.hpp"
#include "game.hpp"
#include "terminal.hpp"

#include <chrono>
#include <csignal>
#include <cstdio>
#include <thread>

namespace {

volatile std::sig_atomic_t interrupted = 0;

void handleInterrupt(int)
{
    interrupted = 1;
}

enum class PlayResult { Menu, Quit };

PlayResult play(const Terminal& terminal)
{
    using Clock = std::chrono::steady_clock;
    constexpr auto tickInterval = std::chrono::nanoseconds{1'000'000'000 / Game::tickRate};

    Game game;
    bool paused = false;
    auto nextTick = Clock::now() + tickInterval;
    terminal.drawGame(game.view(), paused);

    while (!interrupted) {
        const GameView previous = game.view();
        const bool wasPaused = paused;
        const bool wasActive = game.needsTick() && !paused && terminal.gameFits();
        bool resized = false;

        for (int read = 0; read < 16; ++read) {
            const int timeout = read == 0 && !wasActive ? 100 : 0;
            const Key key = terminal.readKey(timeout);
            if (interrupted || key == Key::Quit) {
                return PlayResult::Quit;
            }
            if (key == Key::Select) {
                return PlayResult::Menu;
            }
            if (key == Key::None || key == Key::Resize) {
                resized = key == Key::Resize;
                break;
            }
            if (key == Key::Pause && !game.finished()) {
                paused = !paused;
                break;
            }
            if (key == Key::Restart && (paused || game.finished())) {
                game = Game{};
                paused = false;
                break;
            }
            if (paused || !terminal.gameFits()) {
                continue;
            }
            switch (key) {
            case Key::Left:
                game.steerPaddle(PaddleDirection::Left);
                break;
            case Key::Right:
                game.steerPaddle(PaddleDirection::Right);
                break;
            case Key::Serve:
                game.serve();
                break;
            default:
                break;
            }
        }

        const bool active = game.needsTick() && !paused && terminal.gameFits();
        if (active) {
            const auto now = Clock::now();
            if (!wasActive || resized) {
                nextTick = now + tickInterval;
            }
            for (int tick = 0; tick < 4 && game.needsTick() && nextTick <= now; ++tick) {
                game.tick();
                nextTick += tickInterval;
            }
            if (nextTick <= now) {
                nextTick = now + tickInterval;
            }
        }

        if (resized || paused != wasPaused || game.view() != previous) {
            terminal.drawGame(game.view(), paused);
        }
        if (active && game.needsTick()) {
            std::this_thread::sleep_until(nextTick);
        }
    }

    return PlayResult::Quit;
}

int run()
{
    Terminal terminal;
    if (!terminal.ready()) {
        return 1;
    }

    bool quitSelected = false;
    terminal.drawMenu(quitSelected);

    while (!interrupted) {
        const Key key = terminal.readKey(100);
        if (interrupted || key == Key::Quit) {
            break;
        }
        switch (key) {
        case Key::Up:
        case Key::Down:
            quitSelected = !quitSelected;
            terminal.drawMenu(quitSelected);
            break;
        case Key::Select:
            if (quitSelected || play(terminal) == PlayResult::Quit) {
                return 0;
            }
            terminal.drawMenu(quitSelected);
            break;
        case Key::Resize:
            terminal.drawMenu(quitSelected);
            break;
        default:
            break;
        }
    }

    return 0;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc > 1) {
        return runCommand(argc, argv);
    }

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
