#pragma once

struct screen;

enum class Key {
    None,
    Up,
    Down,
    Select,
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
    Key readKey() const;
    void drawMenu(bool quitSelected) const;
    void drawGameScreen() const;

private:
    screen* screen_ = nullptr;
    bool ready_ = false;
    bool color_ = false;
};
