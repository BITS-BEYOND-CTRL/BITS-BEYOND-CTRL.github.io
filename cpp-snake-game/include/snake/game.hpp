// Emerald Snake — pure game logic (no terminal / OS code lives here).
//
// Keeping the rules in a header-only, dependency-free module means the exact
// same logic drives the interactive terminal game and the --self-test suite,
// and it can be reused from any other front-end later.
#pragma once

#include <algorithm>
#include <deque>
#include <fstream>
#include <random>
#include <string>
#include <vector>

namespace snake {

struct Point {
    int x = 0;
    int y = 0;
    bool operator==(const Point& other) const { return x == other.x && y == other.y; }
    bool operator!=(const Point& other) const { return !(*this == other); }
};

enum class Direction { Up, Down, Left, Right };
enum class Mode { Walls, Wrap };  // Walls: hitting the border ends the game.
                                  // Wrap:  the snake re-enters on the far side.
enum class StepResult { Moved, Ate, Died, Won, Paused, AlreadyOver };

inline Point delta(Direction d) {
    switch (d) {
        case Direction::Up:    return {0, -1};
        case Direction::Down:  return {0, 1};
        case Direction::Left:  return {-1, 0};
        case Direction::Right: return {1, 0};
    }
    return {0, 0};
}

inline bool isOpposite(Direction a, Direction b) {
    const Point da = delta(a);
    const Point db = delta(b);
    return da.x + db.x == 0 && da.y + db.y == 0;
}

// Tick length for a speed level (1 = relaxed … 5 = blazing). Eating food
// gradually tightens the tick, floored so the game stays playable.
inline int tickMsForLevel(int level, int foodsEaten = 0) {
    level = std::clamp(level, 1, 5);
    static const int kBaseMs[] = {0, 220, 180, 140, 100, 70};
    const int spedUp = kBaseMs[level] - (foodsEaten / 5) * 8;
    return std::max(spedUp, 45);
}

struct Config {
    int width = 24;
    int height = 16;
    Mode mode = Mode::Walls;
    int speedLevel = 3;        // 1..5
    unsigned seed = 0x5EEDu;   // deterministic default; the UI reseeds per run
};

class Game {
public:
    explicit Game(Config config = {}) : config_(config), rng_(config.seed) {
        config_.width = std::clamp(config_.width, 6, 80);
        config_.height = std::clamp(config_.height, 6, 60);
        config_.speedLevel = std::clamp(config_.speedLevel, 1, 5);
        reset(config.seed);
    }

    void reset(unsigned seed) {
        rng_.seed(seed);
        snake_.clear();
        const int cx = config_.width / 2;
        const int cy = config_.height / 2;
        // Start three segments long, head first, heading right.
        snake_.push_back({cx, cy});
        snake_.push_back({cx - 1, cy});
        snake_.push_back({cx - 2, cy});
        direction_ = Direction::Right;
        pending_.clear();
        score_ = 0;
        foodsEaten_ = 0;
        alive_ = true;
        won_ = false;
        paused_ = false;
        spawnFood();
    }

    // Queue a turn. Reversals (and duplicates) are dropped, and at most a
    // few turns are buffered so fast double-taps around a corner still work
    // without ever letting the snake fold back into its own neck.
    void setDirection(Direction next) {
        // Ignore turns while paused or finished: buffering them would fire
        // stale turns the moment the game resumes.
        if (paused_ || over()) return;
        const Direction reference = pending_.empty() ? direction_ : pending_.back();
        if (next == reference) return;
        if (snake_.size() > 1 && isOpposite(next, reference)) return;
        if (pending_.size() < 3) pending_.push_back(next);
    }

    StepResult step() {
        if (!alive_ || won_) return StepResult::AlreadyOver;
        if (paused_) return StepResult::Paused;

        if (!pending_.empty()) {
            direction_ = pending_.front();
            pending_.pop_front();
        }

        const Point d = delta(direction_);
        Point head{snake_.front().x + d.x, snake_.front().y + d.y};

        if (config_.mode == Mode::Wrap) {
            head.x = (head.x + config_.width) % config_.width;
            head.y = (head.y + config_.height) % config_.height;
        } else if (head.x < 0 || head.y < 0 || head.x >= config_.width ||
                   head.y >= config_.height) {
            alive_ = false;
            return StepResult::Died;
        }

        const bool eating = (head == food_);
        // The tail cell is about to be vacated, so moving into it is legal —
        // unless we are growing this tick, in which case the tail stays.
        const std::size_t bodyToCheck = eating ? snake_.size() : snake_.size() - 1;
        for (std::size_t i = 0; i < bodyToCheck; ++i) {
            if (snake_[i] == head) {
                alive_ = false;
                return StepResult::Died;
            }
        }

        snake_.push_front(head);
        if (eating) {
            score_ += 10;
            ++foodsEaten_;
            if (!spawnFood()) {  // board completely filled
                won_ = true;
                return StepResult::Won;
            }
            return StepResult::Ate;
        }
        snake_.pop_back();
        return StepResult::Moved;
    }

    // Place food on a uniformly chosen empty cell. Returns false when the
    // board has no empty cell left (the player has filled it and won).
    bool spawnFood() {
        std::vector<Point> empty;
        empty.reserve(static_cast<std::size_t>(config_.width * config_.height));
        for (int y = 0; y < config_.height; ++y) {
            for (int x = 0; x < config_.width; ++x) {
                const Point p{x, y};
                if (std::find(snake_.begin(), snake_.end(), p) == snake_.end()) {
                    empty.push_back(p);
                }
            }
        }
        if (empty.empty()) return false;
        std::uniform_int_distribution<std::size_t> pick(0, empty.size() - 1);
        food_ = empty[pick(rng_)];
        return true;
    }

    void togglePause() { setPaused(!paused_); }
    void setPaused(bool paused) {
        paused_ = paused;
        if (paused_) pending_.clear();  // drop turns queued before pausing
    }
    void setMode(Mode mode) { config_.mode = mode; }
    void setSpeedLevel(int level) { config_.speedLevel = std::clamp(level, 1, 5); }

    const std::deque<Point>& snake() const { return snake_; }
    Point head() const { return snake_.front(); }
    Point food() const { return food_; }
    Direction direction() const { return direction_; }
    Mode mode() const { return config_.mode; }
    int width() const { return config_.width; }
    int height() const { return config_.height; }
    int score() const { return score_; }
    int foodsEaten() const { return foodsEaten_; }
    int speedLevel() const { return config_.speedLevel; }
    int tickMs() const { return tickMsForLevel(config_.speedLevel, foodsEaten_); }
    bool alive() const { return alive_; }
    bool won() const { return won_; }
    bool paused() const { return paused_; }
    bool over() const { return !alive_ || won_; }

    // --- Test hooks (used by --self-test; harmless in production) ----------
    void debugSetSnake(std::deque<Point> body, Direction dir) {
        snake_ = std::move(body);
        direction_ = dir;
        pending_.clear();
        alive_ = true;
        won_ = false;
    }
    bool debugSetFood(Point p) {
        if (p.x < 0 || p.y < 0 || p.x >= config_.width || p.y >= config_.height) return false;
        if (std::find(snake_.begin(), snake_.end(), p) != snake_.end()) return false;
        food_ = p;
        return true;
    }

private:
    Config config_;
    std::mt19937 rng_;
    std::deque<Point> snake_;
    std::deque<Direction> pending_;
    Point food_{0, 0};
    Direction direction_ = Direction::Right;
    int score_ = 0;
    int foodsEaten_ = 0;
    bool alive_ = true;
    bool won_ = false;
    bool paused_ = false;
};

// --- High-score persistence -------------------------------------------------
// Stored as a single integer in a plain-text file so it is easy to inspect,
// back up, or delete to reset. Missing/corrupt files simply mean "no score".

inline int loadHighScore(const std::string& path) {
    std::ifstream in(path);
    int value = 0;
    if (in >> value && value > 0) return value;
    return 0;
}

// Saves only when `score` beats what is on disk. Returns true if it wrote.
inline bool saveHighScore(const std::string& path, int score) {
    if (score <= loadHighScore(path)) return false;
    std::ofstream out(path, std::ios::trunc);
    if (!out) return false;
    out << score << '\n';
    return static_cast<bool>(out);
}

}  // namespace snake
