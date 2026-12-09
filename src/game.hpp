#pragma once

struct GameView {
    int paddleLeft;
    int ballColumn;
    int ballRow;
    bool inFlight;

    bool operator!=(const GameView& other) const;
};

class Game {
public:
    static constexpr int boardWidth = 60;
    static constexpr int boardHeight = 20;
    static constexpr int paddleWidth = 9;
    static constexpr int paddleRow = boardHeight - 2;
    static constexpr int tickRate = 60;

    void movePaddle(int columns);
    void serve();
    void tick();

    bool inFlight() const;
    GameView view() const;

private:
    double paddleCenter() const;

    int paddleLeft_ = (boardWidth - paddleWidth) / 2;
    double ballColumn_ = paddleLeft_ + (paddleWidth - 1) / 2.0;
    double ballRow_ = paddleRow - 1.0;
    double horizontalSpeed_ = 0.0;
    double verticalSpeed_ = 0.0;
    bool inFlight_ = false;
};
