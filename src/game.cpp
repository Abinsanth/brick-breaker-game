#include "game.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr double ballSpeed = 20.0;
constexpr double serveAngle = 0.5;
constexpr double maxBounceAngle = 1.0;
constexpr double stepSeconds = 1.0 / Game::tickRate;
constexpr int substeps = 2; // At this speed the ball moves at most a sixth of a cell per substep.
constexpr double substepSeconds = stepSeconds / substeps;
constexpr double leftWall = 1.0;
constexpr double rightWall = Game::boardWidth - 2.0;
constexpr double topWall = 1.0;
constexpr double paddleFace = Game::paddleRow - 0.5;
constexpr double bottom = Game::boardHeight - 1.0;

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

bool GameView::operator!=(const GameView& other) const
{
    return paddleLeft != other.paddleLeft || ballColumn != other.ballColumn ||
           ballRow != other.ballRow || inFlight != other.inFlight;
}

double Game::paddleCenter() const
{
    return paddleLeft_ + (paddleWidth - 1) / 2.0;
}

void Game::movePaddle(int columns)
{
    paddleLeft_ = std::clamp(paddleLeft_ + columns, 1, boardWidth - paddleWidth - 1);
    if (!inFlight_) {
        ballColumn_ = paddleCenter();
    }
}

void Game::serve()
{
    if (!inFlight_) {
        horizontalSpeed_ = ballSpeed * std::sin(serveAngle);
        verticalSpeed_ = -ballSpeed * std::cos(serveAngle);
        inFlight_ = true;
    }
}

void Game::tick()
{
    for (int step = 0; inFlight_ && step < substeps; ++step) {
        const double nextColumn = ballColumn_ + horizontalSpeed_ * substepSeconds;
        const double nextRow = ballRow_ + verticalSpeed_ * substepSeconds;
        if (verticalSpeed_ > 0 && ballRow_ <= paddleFace && nextRow >= paddleFace) {
            const double untilContact = (paddleFace - ballRow_) / verticalSpeed_;
            const double contact = reflectSide(ballColumn_ + horizontalSpeed_ * untilContact);
            const double offset = (contact - paddleCenter()) / (paddleWidth / 2.0);
            if (std::abs(offset) <= 1.0) {
                const double angle = offset * maxBounceAngle;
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
            ballColumn_ = paddleCenter();
            ballRow_ = paddleRow - 1.0;
            inFlight_ = false;
        }
    }
}

bool Game::inFlight() const
{
    return inFlight_;
}

GameView Game::view() const
{
    return {paddleLeft_, static_cast<int>(std::lround(ballColumn_)),
            std::min(boardHeight - 2, static_cast<int>(std::lround(ballRow_))), inFlight_};
}
