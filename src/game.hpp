#pragma once

#include <cstdint>

enum class GamePhase { AwaitingServe, InFlight, Won, Lost };
enum class PaddleDirection { Left = -1, Right = 1 };

struct GameView {
    int paddleLeft;
    int ballColumn;
    int ballRow;
    GamePhase phase;
    std::uint32_t remainingBricks;
    int score;
    int lives;
    int level;

    bool hasBrick(int index) const;
    bool operator!=(const GameView& other) const;
};

class Game {
public:
    static constexpr int boardWidth = 60;
    static constexpr int boardHeight = 20;
    static constexpr int paddleWidth = 9;
    static constexpr int paddleRow = boardHeight - 2;
    static constexpr int tickRate = 60;
    static constexpr int levelCount = 3;
    static constexpr int brickColumns = 8;
    static constexpr int brickCount = 3 * brickColumns;
    static constexpr int brickWidth = 5;

    static constexpr int brickColumn(int index) { return 3 + (index % brickColumns) * 7; }
    static constexpr int brickRow(int index) { return 3 + (index / brickColumns) * 2; }

    Game();

    void steerPaddle(PaddleDirection direction);
    void serve();
    void tick();

    bool needsTick() const;
    bool inFlight() const;
    bool finished() const;
    GameView view() const;

private:
    static constexpr int centeredPaddleLeft = (boardWidth - paddleWidth) / 2;

    double paddleCenter() const;
    void resetServe();

    double paddleLeft_ = centeredPaddleLeft;
    double paddleTarget_ = centeredPaddleLeft;
    double ballColumn_ = paddleLeft_ + (paddleWidth - 1) / 2.0;
    double ballRow_ = paddleRow - 1.0;
    double horizontalSpeed_ = 0.0;
    double verticalSpeed_ = 0.0;
    GamePhase phase_ = GamePhase::AwaitingServe;
    std::uint32_t remainingBricks_;
    int levelIndex_ = 0;
    int score_ = 0;
    int lives_ = 3;
};
