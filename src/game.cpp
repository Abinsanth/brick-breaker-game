#include "game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {

struct Level {
    std::uint32_t bricks;
    double ballSpeed;
};

constexpr std::array<Level, Game::levelCount> levels{{
    {0b11111111'11111111'11111111u, 12.0},
    {0b01111110'00111100'00011000u, 15.0},
    {0b11111111'10111101'11011011u, 18.0},
}};
constexpr double serveAngle = 0.4;
constexpr double maxBounceAngle = 1.0;
constexpr double stepSeconds = 1.0 / Game::tickRate;
constexpr int substeps = 2;
constexpr double substepSeconds = stepSeconds / substeps;
constexpr double paddleSpeed = 60.0;
constexpr double paddleStep = paddleSpeed * substepSeconds;
constexpr double paddleTapDistance = 6.0;
constexpr double maxPaddleLead = 10.0;
constexpr double leftWall = 1.0;
constexpr double rightWall = Game::boardWidth - 2.0;
constexpr double topWall = 1.0;
constexpr double paddleFace = Game::paddleRow - 0.5;
constexpr double bottom = Game::boardHeight - 1.0;
constexpr int pointsPerBrick = 10;

constexpr std::uint32_t brickBit(int index)
{
    return std::uint32_t{1} << index;
}

struct AxisTimes {
    double enter;
    double leave;
};

// Times are fractions of a substep, with an unbounded interval for an axis
// that stays inside the brick.
AxisTimes sweepAxis(double position, double delta, double low, double high)
{
    if (delta == 0.0) {
        constexpr double infinity = std::numeric_limits<double>::infinity();
        return position >= low && position <= high ? AxisTimes{-infinity, infinity}
                                                   : AxisTimes{infinity, -infinity};
    }

    const double first = (low - position) / delta;
    const double second = (high - position) / delta;
    return {std::min(first, second), std::max(first, second)};
}

struct BrickHit {
    int index = -1;
    double time = 1.0;
    bool flipColumn = false;
    bool flipRow = false;
};

BrickHit findBrickHit(std::uint32_t bricks, double column, double row, double dx, double dy)
{
    BrickHit hit;
    if (std::max(row, row + dy) < Game::brickRow(0) - 0.5 ||
        std::min(row, row + dy) > Game::brickRow(Game::brickCount - 1) + 0.5) {
        return hit;
    }

    constexpr double cornerTolerance = 1e-9;
    for (int index = 0; index < Game::brickCount; ++index) {
        if ((bricks & brickBit(index)) == 0) {
            continue;
        }
        const double left = Game::brickColumn(index) - 0.5;
        const double top = Game::brickRow(index) - 0.5;
        const auto across = sweepAxis(column, dx, left, left + Game::brickWidth);
        const auto down = sweepAxis(row, dy, top, top + 1.0);
        const double enter = std::max(across.enter, down.enter);
        const double leave = std::min(across.leave, down.leave);
        if (enter < 0.0 || enter > 1.0 || enter >= leave ||
            (hit.index >= 0 && enter >= hit.time)) {
            continue;
        }
        hit = {index, enter, enter - across.enter <= cornerTolerance,
                             enter - down.enter <= cornerTolerance};
    }
    return hit;
}

double reflectSide(double column)
{
    if (column < leftWall) {
        return 2 * leftWall - column;
    }
    if (column > rightWall) {
        return 2 * rightWall - column;
    }
    return column;
}

} // namespace

bool GameView::hasBrick(int index) const
{
    return (remainingBricks & brickBit(index)) != 0;
}

bool GameView::operator!=(const GameView& other) const
{
    return paddleLeft != other.paddleLeft || ballColumn != other.ballColumn ||
           ballRow != other.ballRow || phase != other.phase ||
           remainingBricks != other.remainingBricks || score != other.score ||
           lives != other.lives || level != other.level;
}

Game::Game() : remainingBricks_(levels.front().bricks)
{
}

double Game::paddleCenter() const
{
    return paddleLeft_ + (paddleWidth - 1) / 2.0;
}

void Game::resetServe()
{
    ballColumn_ = paddleCenter();
    ballRow_ = paddleRow - 1.0;
    horizontalSpeed_ = 0.0;
    verticalSpeed_ = 0.0;
    phase_ = GamePhase::AwaitingServe;
}

void Game::steerPaddle(PaddleDirection direction)
{
    if (finished()) {
        return;
    }

    const double sign = static_cast<int>(direction);
    // Keep a short glide between repeat events and cancel it when direction reverses.
    const double queuedDistance = std::max(0.0, (paddleTarget_ - paddleLeft_) * sign);
    const double travel = std::min(maxPaddleLead, paddleTapDistance + queuedDistance);
    paddleTarget_ = std::clamp(paddleLeft_ + sign * travel, 1.0,
                               static_cast<double>(boardWidth - paddleWidth - 1));
}

void Game::serve()
{
    if (phase_ == GamePhase::AwaitingServe) {
        const double ballSpeed = levels[levelIndex_].ballSpeed;
        horizontalSpeed_ = ballSpeed * std::sin(serveAngle);
        verticalSpeed_ = -ballSpeed * std::cos(serveAngle);
        phase_ = GamePhase::InFlight;
    }
}

void Game::tick()
{
    for (int step = 0; needsTick() && step < substeps; ++step) {
        const double previousPaddleLeft = paddleLeft_;
        paddleLeft_ = std::clamp(paddleTarget_, paddleLeft_ - paddleStep, paddleLeft_ + paddleStep);
        if (!inFlight()) {
            ballColumn_ = paddleCenter();
            continue;
        }

        const double dx = horizontalSpeed_ * substepSeconds;
        const double dy = verticalSpeed_ * substepSeconds;
        const BrickHit hit = findBrickHit(remainingBricks_, ballColumn_, ballRow_, dx, dy);
        if (hit.index >= 0) {
            remainingBricks_ &= ~brickBit(hit.index);
            score_ += pointsPerBrick;
            if (remainingBricks_ == 0) {
                if (levelIndex_ + 1 == levelCount) {
                    phase_ = GamePhase::Won;
                } else {
                    remainingBricks_ = levels[++levelIndex_].bricks;
                    paddleLeft_ = centeredPaddleLeft;
                    paddleTarget_ = centeredPaddleLeft;
                    resetServe();
                }
                return;
            }

            // Use the rest of the substep to move away from the struck faces.
            // Brick spacing keeps the rest of this short step away from other surfaces.
            ballColumn_ += dx * (hit.flipColumn ? 2 * hit.time - 1 : 1);
            ballRow_ += dy * (hit.flipRow ? 2 * hit.time - 1 : 1);
            if (hit.flipColumn) {
                horizontalSpeed_ = -horizontalSpeed_;
            }
            if (hit.flipRow) {
                verticalSpeed_ = -verticalSpeed_;
            }
            continue;
        }

        const double nextColumn = ballColumn_ + dx;
        const double nextRow = ballRow_ + dy;
        if (verticalSpeed_ > 0 && ballRow_ <= paddleFace && nextRow >= paddleFace) {
            const double untilContact = (paddleFace - ballRow_) / verticalSpeed_;
            const double contact = reflectSide(ballColumn_ + horizontalSpeed_ * untilContact);
            const double travel = paddleSpeed * untilContact;
            const double leftAtContact = std::clamp(paddleTarget_, previousPaddleLeft - travel,
                                                    previousPaddleLeft + travel);
            const double centerAtContact = leftAtContact + (paddleWidth - 1) / 2.0;
            const double offset = (contact - centerAtContact) / (paddleWidth / 2.0);
            if (std::abs(offset) <= 1.0) {
                const double angle = offset * maxBounceAngle;
                const double ballSpeed = levels[levelIndex_].ballSpeed;
                horizontalSpeed_ = ballSpeed * std::sin(angle);
                verticalSpeed_ = -ballSpeed * std::cos(angle);
                const double remaining = substepSeconds - untilContact;
                ballColumn_ = contact + horizontalSpeed_ * remaining;
                ballRow_ = paddleFace + verticalSpeed_ * remaining;
                // A paddle at the edge can send the ball into the adjacent side wall.
                const double reflected = reflectSide(ballColumn_);
                if (reflected != ballColumn_) {
                    horizontalSpeed_ = -horizontalSpeed_;
                    ballColumn_ = reflected;
                }
                continue;
            }
        }

        ballColumn_ = reflectSide(nextColumn);
        if (ballColumn_ != nextColumn) {
            horizontalSpeed_ = -horizontalSpeed_;
        }

        ballRow_ = nextRow;
        if (ballRow_ < topWall) {
            ballRow_ = 2 * topWall - ballRow_;
            verticalSpeed_ = -verticalSpeed_;
        } else if (ballRow_ >= bottom) {
            --lives_;
            if (lives_ == 0) {
                phase_ = GamePhase::Lost;
            } else {
                resetServe();
            }
        }
    }
}

bool Game::needsTick() const
{
    return inFlight() || (phase_ == GamePhase::AwaitingServe && paddleLeft_ != paddleTarget_);
}

bool Game::inFlight() const
{
    return phase_ == GamePhase::InFlight;
}

bool Game::finished() const
{
    return phase_ == GamePhase::Won || phase_ == GamePhase::Lost;
}

GameView Game::view() const
{
    return {static_cast<int>(std::lround(paddleLeft_)), static_cast<int>(std::lround(ballColumn_)),
            std::min(boardHeight - 2, static_cast<int>(std::lround(ballRow_))),
            phase_, remainingBricks_, score_, lives_, levelIndex_ + 1};
}
