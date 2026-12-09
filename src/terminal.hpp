#pragma once

struct screen;
struct GameView;

enum class Key {
    None,
    Up,
    Down,
    Select,
    Left,
    Right,
    Serve,
    Restart,
    Pause,
    Quit,
    Resize,
};

class Terminal {
public:
    Terminal();
    ~Terminal();

    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    bool ready() const;
    bool gameFits() const;
    Key readKey(int timeoutMs) const;
    void drawMenu(bool quitSelected) const;
    void drawGame(const GameView& game, bool paused) const;

private:
    screen* screen_ = nullptr;
    bool ready_ = false;
    bool color_ = false;
};
