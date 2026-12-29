// --self-test: real assertions over the game logic in snake/game.hpp.
// A tiny hand-rolled checker (not assert()) so the tests still run in
// optimised / NDEBUG builds, and every failure is reported, not just the first.
#pragma once

#include <cstdio>
#include <deque>
#include <string>

#include "snake/game.hpp"

namespace selftest {

struct Runner {
    int passed = 0;
    int failed = 0;

    void check(bool condition, const char* name, const char* file, int line) {
        if (condition) {
            ++passed;
            std::printf("  ok   %s\n", name);
        } else {
            ++failed;
            std::printf("  FAIL %s  (%s:%d)\n", name, file, line);
        }
    }
};

#define CHECK(runner, cond, name) (runner).check(static_cast<bool>(cond), name, __FILE__, __LINE__)

inline snake::Config smallConfig(snake::Mode mode = snake::Mode::Walls, unsigned seed = 42) {
    snake::Config c;
    c.width = 12;
    c.height = 10;
    c.mode = mode;
    c.speedLevel = 3;
    c.seed = seed;
    return c;
}

inline bool foodOnSnake(const snake::Game& g) {
    for (const auto& p : g.snake()) {
        if (p == g.food()) return true;
    }
    return false;
}

inline int run() {
    using namespace snake;
    Runner r;
    std::printf("Emerald Snake self-test\n");

    // --- Initial state ------------------------------------------------------
    {
        Game g(smallConfig());
        CHECK(r, g.snake().size() == 3, "starts three segments long");
        CHECK(r, g.direction() == Direction::Right, "starts heading right");
        CHECK(r, g.score() == 0 && g.foodsEaten() == 0, "starts with zero score");
        CHECK(r, g.alive() && !g.over() && !g.paused(), "starts alive and unpaused");
        CHECK(r, !foodOnSnake(g), "initial food is not on the snake");
        CHECK(r, g.food().x >= 0 && g.food().x < g.width() &&
                     g.food().y >= 0 && g.food().y < g.height(),
              "initial food is inside the board");
    }

    // --- Plain movement -------------------------------------------------------
    {
        Game g(smallConfig());
        const Point before = g.head();
        CHECK(r, g.step() == StepResult::Moved, "plain step reports Moved");
        CHECK(r, g.head().x == before.x + 1 && g.head().y == before.y,
              "head moves one cell right");
        CHECK(r, g.snake().size() == 3, "length unchanged when not eating");
    }

    // --- Turning, and reversal protection -------------------------------------
    {
        Game g(smallConfig());
        g.setDirection(Direction::Left);  // straight into its own neck
        g.step();
        CHECK(r, g.direction() == Direction::Right, "180-degree reversal is ignored");
        CHECK(r, g.alive(), "ignored reversal does not kill the snake");

        g.setDirection(Direction::Up);
        const Point before = g.head();
        g.step();
        CHECK(r, g.head().y == before.y - 1 && g.head().x == before.x,
              "turning up moves the head up");

        // Two quick turns inside one tick (up -> left) must both apply,
        // one per tick, without ever reversing.
        Game g2(smallConfig());
        g2.setDirection(Direction::Up);
        g2.setDirection(Direction::Left);
        g2.step();
        CHECK(r, g2.direction() == Direction::Up, "queued turn 1 applies first");
        g2.step();
        CHECK(r, g2.direction() == Direction::Left, "queued turn 2 applies next tick");
        CHECK(r, g2.alive(), "queued cornering does not self-collide");
    }

    // --- Eating: growth, score, respawn ---------------------------------------
    {
        Game g(smallConfig());
        const Point ahead{g.head().x + 1, g.head().y};
        CHECK(r, g.debugSetFood(ahead), "food can be placed ahead of the head");
        CHECK(r, g.step() == StepResult::Ate, "stepping onto food reports Ate");
        CHECK(r, g.snake().size() == 4, "snake grows by one when eating");
        CHECK(r, g.score() == 10, "eating scores 10 points");
        CHECK(r, g.foodsEaten() == 1, "food counter increments");
        CHECK(r, !foodOnSnake(g), "respawned food is not on the snake");
        CHECK(r, g.food() != ahead, "respawned food moved to a new cell");
    }

    // --- Food spawn never lands on the snake (many seeds / long snake) --------
    {
        bool allClear = true;
        for (unsigned seed = 0; seed < 200; ++seed) {
            Game g(smallConfig(Mode::Walls, seed));
            // Grow a long snake covering most of the top rows.
            std::deque<Point> body;
            for (int y = 0; y < 6; ++y)
                for (int x = 0; x < 12; ++x) body.push_back({x, y});
            g.debugSetSnake(body, Direction::Right);
            if (!g.spawnFood() || foodOnSnake(g)) allClear = false;
            if (g.food().y < 6) allClear = false;  // only rows 6..9 are free
        }
        CHECK(r, allClear, "food spawn avoids the snake across 200 seeds (long snake)");

        // One empty cell left: food must land exactly there.
        Game g(smallConfig());
        std::deque<Point> almostFull;
        for (int y = 0; y < 10; ++y)
            for (int x = 0; x < 12; ++x)
                if (!(x == 11 && y == 9)) almostFull.push_back({x, y});
        g.debugSetSnake(almostFull, Direction::Right);
        CHECK(r, g.spawnFood(), "spawn succeeds with one cell free");
        CHECK(r, g.food() == Point({11, 9}), "food lands in the only free cell");

        // Completely full board: spawn reports failure instead of looping.
        almostFull.push_back({11, 9});
        g.debugSetSnake(almostFull, Direction::Right);
        CHECK(r, !g.spawnFood(), "spawn fails cleanly on a full board");
    }

    // --- Wall collision (Walls mode) -------------------------------------------
    {
        Game g(smallConfig(Mode::Walls));
        g.debugSetSnake({{11, 5}, {10, 5}, {9, 5}}, Direction::Right);
        g.debugSetFood({0, 0});
        CHECK(r, g.step() == StepResult::Died, "hitting the right wall dies (Walls)");
        CHECK(r, !g.alive() && g.over(), "wall death marks the game over");
        CHECK(r, g.step() == StepResult::AlreadyOver, "stepping after death is a no-op");

        Game g2(smallConfig(Mode::Walls));
        g2.debugSetSnake({{5, 0}, {5, 1}, {5, 2}}, Direction::Up);
        g2.debugSetFood({0, 9});
        CHECK(r, g2.step() == StepResult::Died, "hitting the top wall dies (Walls)");
    }

    // --- Wrap mode ---------------------------------------------------------------
    {
        Game g(smallConfig(Mode::Wrap));
        g.debugSetSnake({{11, 5}, {10, 5}, {9, 5}}, Direction::Right);
        g.debugSetFood({5, 0});
        CHECK(r, g.step() == StepResult::Moved, "crossing the edge is legal (Wrap)");
        CHECK(r, g.head() == Point({0, 5}), "head wraps to the opposite side");
        CHECK(r, g.alive(), "wrap crossing keeps the snake alive");

        Game g2(smallConfig(Mode::Wrap));
        g2.debugSetSnake({{5, 0}, {5, 1}, {5, 2}}, Direction::Up);
        g2.debugSetFood({0, 9});
        g2.step();
        CHECK(r, g2.head() == Point({5, 9}), "vertical wrap lands on the bottom row");
    }

    // --- Self collision ------------------------------------------------------------
    {
        Game g(smallConfig());
        // Head at (5,5) moving down into its own body at (5,6).
        g.debugSetSnake({{5, 5}, {5, 4}, {4, 4}, {4, 5}, {4, 6}, {5, 6}, {6, 6}},
                        Direction::Down);
        g.debugSetFood({0, 0});
        CHECK(r, g.step() == StepResult::Died, "running into its own body dies");

        // Moving into the cell the tail is vacating is legal.
        Game g2(smallConfig());
        g2.debugSetSnake({{5, 5}, {4, 5}, {4, 6}, {5, 6}}, Direction::Down);
        g2.debugSetFood({0, 0});
        CHECK(r, g2.step() == StepResult::Moved, "moving into the vacating tail cell is legal");
        CHECK(r, g2.alive() && g2.head() == Point({5, 6}), "tail-chase move lands correctly");
    }

    // --- Pause ----------------------------------------------------------------------
    {
        Game g(smallConfig());
        const Point before = g.head();
        g.togglePause();
        CHECK(r, g.paused(), "togglePause pauses");
        CHECK(r, g.step() == StepResult::Paused, "step while paused reports Paused");
        CHECK(r, g.head() == before, "snake does not move while paused");
        // Turns pressed while paused must not buffer and fire on resume.
        g.setDirection(Direction::Up);
        g.setDirection(Direction::Left);
        g.togglePause();
        CHECK(r, g.step() == StepResult::Moved, "unpausing resumes movement");
        CHECK(r, g.direction() == Direction::Right,
              "direction inputs while paused are ignored, not buffered");
        g.step();
        CHECK(r, g.direction() == Direction::Right,
              "no stale buffered turn fires after unpausing");

        // Same once the game is over.
        Game over(smallConfig(Mode::Walls));
        over.debugSetSnake({{11, 5}, {10, 5}, {9, 5}}, Direction::Right);
        over.debugSetFood({0, 0});
        over.step();  // dies on the wall
        over.setDirection(Direction::Up);
        CHECK(r, over.direction() == Direction::Right,
              "direction inputs after game over are ignored");
    }

    // --- Speed levels ------------------------------------------------------------------
    {
        CHECK(r, tickMsForLevel(1) > tickMsForLevel(2) &&
                     tickMsForLevel(2) > tickMsForLevel(3) &&
                     tickMsForLevel(3) > tickMsForLevel(4) &&
                     tickMsForLevel(4) > tickMsForLevel(5),
              "higher speed level means a shorter tick");
        CHECK(r, tickMsForLevel(0) == tickMsForLevel(1), "speed level clamps at 1");
        CHECK(r, tickMsForLevel(99) == tickMsForLevel(5), "speed level clamps at 5");
        CHECK(r, tickMsForLevel(5, 1000) >= 45, "tick never drops below the playable floor");
        CHECK(r, tickMsForLevel(3, 10) < tickMsForLevel(3, 0),
              "eating food gradually speeds the game up");

        Game g(smallConfig());
        g.setSpeedLevel(5);
        CHECK(r, g.speedLevel() == 5 && g.tickMs() == tickMsForLevel(5, 0),
              "setSpeedLevel applies to the game tick");
    }

    // --- Mode switching / reset ---------------------------------------------------------
    {
        Game g(smallConfig(Mode::Walls));
        g.setMode(Mode::Wrap);
        CHECK(r, g.mode() == Mode::Wrap, "mode can switch to Wrap");
        g.debugSetSnake({{11, 5}, {10, 5}, {9, 5}}, Direction::Right);
        g.debugSetFood({5, 0});
        g.step();
        CHECK(r, g.alive(), "switched mode takes effect immediately");

        g.reset(7);
        CHECK(r, g.snake().size() == 3 && g.score() == 0 && g.alive(),
              "reset restores the starting state");
    }

    // --- Determinism ----------------------------------------------------------------------
    {
        Game a(smallConfig(Mode::Walls, 1234));
        Game b(smallConfig(Mode::Walls, 1234));
        CHECK(r, a.food() == b.food(), "same seed spawns food in the same place");
    }

    // --- High-score file ---------------------------------------------------------------------
    {
        const std::string path = "snake_selftest_highscore.tmp";
        std::remove(path.c_str());
        CHECK(r, loadHighScore(path) == 0, "missing high-score file reads as 0");
        CHECK(r, saveHighScore(path, 120), "first high score is written");
        CHECK(r, loadHighScore(path) == 120, "high score reads back");
        CHECK(r, !saveHighScore(path, 50), "a lower score does not overwrite the record");
        CHECK(r, loadHighScore(path) == 120, "record survives a lower score");
        CHECK(r, saveHighScore(path, 200), "a higher score replaces the record");
        CHECK(r, loadHighScore(path) == 200, "new record reads back");
        std::remove(path.c_str());
    }

    std::printf("%s: %d passed, %d failed\n", r.failed == 0 ? "PASS" : "FAIL",
                r.passed, r.failed);
    return r.failed == 0 ? 0 : 1;
}

}  // namespace selftest

#undef CHECK
