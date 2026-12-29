// Emerald Snake — a zero-dependency C++17 terminal game.
//
//   ./snake                play (Walls mode, speed 3)
//   ./snake --wrap         edges wrap around instead of killing you
//   ./snake --speed 5      start at speed level 1..5
//   ./snake --self-test    run the logic test suite and exit
//   ./snake --help         full option list
//
// All game rules live in include/snake/game.hpp; this file is only the
// terminal front-end (raw-mode keyboard input + ANSI rendering).

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "snake/game.hpp"
#include "self_test.hpp"

#ifdef _WIN32
#include <conio.h>
#include <io.h>
#include <windows.h>
#else
#include <sys/select.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace {

using snake::Direction;
using snake::Game;
using snake::Mode;

// ---------------------------------------------------------------------------
// Terminal handling
// ---------------------------------------------------------------------------

struct Terminal {
    bool active = false;
#ifndef _WIN32
    termios original{};
#endif

    bool init() {
#ifdef _WIN32
        if (!_isatty(_fileno(stdin)) || !_isatty(_fileno(stdout))) return false;
        SetConsoleOutputCP(CP_UTF8);
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD mode = 0;
        if (GetConsoleMode(out, &mode)) {
            SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
        }
#else
        if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return false;
        if (tcgetattr(STDIN_FILENO, &original) != 0) return false;
        termios raw = original;
        raw.c_lflag &= static_cast<unsigned>(~(ICANON | ECHO | ISIG));
        raw.c_iflag &= static_cast<unsigned>(~(IXON | ICRNL));
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
#endif
        active = true;
        std::cout << "\033[?25l\033[2J\033[H";  // hide cursor, clear screen
        std::cout.flush();
        return true;
    }

    void restore() {
        if (!active) return;
        active = false;
        std::cout << "\033[0m\033[?25h\n";  // reset colours, show cursor
        std::cout.flush();
#ifndef _WIN32
        tcsetattr(STDIN_FILENO, TCSANOW, &original);
#endif
    }

    ~Terminal() { restore(); }
};

// ---------------------------------------------------------------------------
// Keyboard input (non-blocking, with timeout)
// ---------------------------------------------------------------------------

enum class Key {
    None, Up, Down, Left, Right, Pause, Quit, Restart, ToggleMode,
    Faster, Slower, Speed1, Speed2, Speed3, Speed4, Speed5, Other
};

Key keyForChar(char c) {
    switch (c) {
        case 'w': case 'W': case 'k': case 'K': return Key::Up;
        case 's': case 'S': case 'j': case 'J': return Key::Down;
        case 'a': case 'A': case 'h': case 'H': return Key::Left;
        case 'd': case 'D': case 'l': case 'L': return Key::Right;
        case 'p': case 'P': case ' ': return Key::Pause;
        case 'q': case 'Q': case 3: return Key::Quit;  // q or Ctrl-C
        case 'r': case 'R': return Key::Restart;
        case 'm': case 'M': return Key::ToggleMode;
        case '+': case '=': case ']': return Key::Faster;
        case '-': case '_': case '[': return Key::Slower;
        case '1': return Key::Speed1;
        case '2': return Key::Speed2;
        case '3': return Key::Speed3;
        case '4': return Key::Speed4;
        case '5': return Key::Speed5;
        default: return Key::Other;
    }
}

#ifdef _WIN32
Key pollKey(int timeoutMs) {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (_kbhit()) {
            const int c = _getch();
            if (c == 0 || c == 224) {  // arrow / function key prefix
                switch (_getch()) {
                    case 72: return Key::Up;
                    case 80: return Key::Down;
                    case 75: return Key::Left;
                    case 77: return Key::Right;
                    default: return Key::Other;
                }
            }
            if (c == 27) return Key::Quit;  // Esc
            return keyForChar(static_cast<char>(c));
        }
        Sleep(5);
    }
    return Key::None;
}
#else
Key pollKey(int timeoutMs) {
    static std::string buffer;  // bytes read but not yet parsed

    auto waitReadable = [](int ms) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);
        timeval tv{ms / 1000, (ms % 1000) * 1000};
        return select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0;
    };

    if (buffer.empty()) {
        if (!waitReadable(timeoutMs)) return Key::None;
        char chunk[64];
        const ssize_t n = read(STDIN_FILENO, chunk, sizeof(chunk));
        if (n <= 0) return Key::None;
        buffer.append(chunk, static_cast<std::size_t>(n));
    }

    const unsigned char first = static_cast<unsigned char>(buffer[0]);
    if (first == 27) {  // Esc alone, or an escape sequence (arrows, F-keys…)
        auto readMore = [&]() {
            if (!waitReadable(15)) return false;
            char chunk[64];
            const ssize_t n = read(STDIN_FILENO, chunk, sizeof(chunk));
            if (n <= 0) return false;
            buffer.append(chunk, static_cast<std::size_t>(n));
            return true;
        };
        if (buffer.size() == 1) readMore();
        if (buffer.size() == 1) {  // nothing followed: bare Esc quits
            buffer.clear();
            return Key::Quit;
        }
        if (buffer[1] == '[') {  // CSI: ESC [ params/intermediates final
            // Consume the WHOLE sequence (e.g. Delete = ESC[3~, F5 = ESC[15~)
            // so trailing bytes never leak into the input as game keys.
            for (;;) {
                std::size_t i = 2;
                while (i < buffer.size() &&
                       static_cast<unsigned char>(buffer[i]) >= 0x20 &&
                       static_cast<unsigned char>(buffer[i]) <= 0x3F) {
                    ++i;  // parameter (0x30-0x3F) / intermediate (0x20-0x2F) bytes
                }
                if (i < buffer.size() &&
                    static_cast<unsigned char>(buffer[i]) >= 0x40 &&
                    static_cast<unsigned char>(buffer[i]) <= 0x7E) {
                    const char finalByte = buffer[i];
                    buffer.erase(0, i + 1);
                    switch (finalByte) {  // plain and modified arrows alike
                        case 'A': return Key::Up;
                        case 'B': return Key::Down;
                        case 'C': return Key::Right;
                        case 'D': return Key::Left;
                        default: return Key::Other;
                    }
                }
                if (i < buffer.size()) {  // malformed byte: drop sequence so far
                    buffer.erase(0, i);
                    return Key::Other;
                }
                if (!readMore()) {  // truncated sequence: drop it, don't quit
                    buffer.clear();
                    return Key::Other;
                }
            }
        }
        if (buffer[1] == 'O') {  // SS3: ESC O final (arrows / F1-F4)
            if (buffer.size() < 3) readMore();
            if (buffer.size() < 3) {
                buffer.clear();
                return Key::Other;
            }
            const char code = buffer[2];
            buffer.erase(0, 3);
            switch (code) {
                case 'A': return Key::Up;
                case 'B': return Key::Down;
                case 'C': return Key::Right;
                case 'D': return Key::Left;
                default: return Key::Other;
            }
        }
        // Any other ESC-prefixed input (Alt+key, unknown sequence): ignore
        // it instead of quitting — only a bare Esc quits.
        buffer.erase(0, 2);
        return Key::Other;
    }

    buffer.erase(0, 1);
    return keyForChar(static_cast<char>(first));
}
#endif

// ---------------------------------------------------------------------------
// Rendering — emerald theme, 256-colour ANSI
// ---------------------------------------------------------------------------

const char* kReset = "\033[0m";
const char* kTitle = "\033[1;38;5;48m";    // bright emerald
const char* kBorder = "\033[38;5;29m";     // deep emerald
const char* kHead = "\033[1;38;5;82m";     // vivid green
const char* kFood = "\033[1;38;5;203m";    // ruby red (contrast)
const char* kText = "\033[38;5;252m";
const char* kDim = "\033[38;5;245m";
const char* kDot = "\033[38;5;238m";
const char* kGold = "\033[1;38;5;220m";
const char* kBodyShades[] = {"\033[38;5;42m", "\033[38;5;35m", "\033[38;5;29m"};

std::string repeat(const std::string& piece, int times) {
    std::string out;
    for (int i = 0; i < times; ++i) out += piece;
    return out;
}

void render(const Game& game, int highScore, bool newRecord) {
    const int w = game.width();
    const int h = game.height();

    // 0 empty, 1 food, 2 body (value-2 = shade index), 100 head
    std::vector<int> grid(static_cast<std::size_t>(w * h), 0);
    grid[static_cast<std::size_t>(game.food().y * w + game.food().x)] = 1;
    int segment = 0;
    for (auto it = game.snake().rbegin(); it != game.snake().rend(); ++it, ++segment) {
        const bool isHead = (segment == static_cast<int>(game.snake().size()) - 1);
        grid[static_cast<std::size_t>(it->y * w + it->x)] =
            isHead ? 100 : 2 + (segment % 3);
    }

    std::string frame = "\033[H";
    frame += std::string(kTitle) + "  🐍 EMERALD SNAKE" + kReset;
    frame += std::string(kText) + "   Score " + std::to_string(game.score()) +
             "   Best " + std::to_string(std::max(highScore, game.score())) +
             "   Length " + std::to_string(game.snake().size()) + kReset + "\033[K\n";
    frame += std::string(kDim) + "  Speed " + std::to_string(game.speedLevel()) +
             "/5   Mode " + (game.mode() == Mode::Wrap ? "Wrap" : "Walls") +
             "   Food eaten " + std::to_string(game.foodsEaten()) + kReset + "\033[K\n";

    frame += std::string(kBorder) + "  ╔" + repeat("══", w) + "╗" + kReset + "\033[K\n";
    for (int y = 0; y < h; ++y) {
        frame += std::string(kBorder) + "  ║" + kReset;
        for (int x = 0; x < w; ++x) {
            const int cell = grid[static_cast<std::size_t>(y * w + x)];
            if (cell == 100) {
                frame += std::string(kHead) + "██" + kReset;
            } else if (cell >= 2) {
                frame += std::string(kBodyShades[cell - 2]) + "██" + kReset;
            } else if (cell == 1) {
                frame += std::string(kFood) + "◆ " + kReset;
            } else {
                frame += std::string(kDot) + "· " + kReset;
            }
        }
        frame += std::string(kBorder) + "║" + kReset + "\033[K\n";
    }
    frame += std::string(kBorder) + "  ╚" + repeat("══", w) + "╝" + kReset + "\033[K\n";

    if (game.won()) {
        frame += std::string(kGold) + "  🏆 You filled the whole board — you win!" +
                 kReset + kText + "  Final score " + std::to_string(game.score()) +
                 (newRecord ? std::string(kGold) + "  ★ New high score!" + kReset : "") +
                 kReset + "\033[K\n";
    } else if (!game.alive()) {
        frame += std::string(kFood) + "  💀 Game over!" + kReset + kText +
                 "  Final score " + std::to_string(game.score()) +
                 (newRecord ? std::string(kGold) + "  ★ New high score!" + kReset : "") +
                 kReset + "\033[K\n";
    } else if (game.paused()) {
        frame += std::string(kGold) + "  ⏸  Paused" + kReset + kDim +
                 " — press P or Space to resume" + kReset + "\033[K\n";
    } else {
        frame += "\033[K\n";
    }

    frame += std::string(kDim) +
             "  WASD / arrows move · P pause · M wrap/walls · 1-5 speed · R restart · Q quit" +
             kReset + "\033[K\n";
    frame += "\033[J";  // clear anything below (e.g. after a smaller board)
    std::cout << frame;
    std::cout.flush();
}

// ---------------------------------------------------------------------------
// CLI
// ---------------------------------------------------------------------------

void printUsage(const char* program) {
    std::printf(
        "Emerald Snake — a zero-dependency C++17 terminal game\n\n"
        "Usage: %s [options]\n\n"
        "  --wrap            edges wrap around (default: walls kill you)\n"
        "  --walls           hitting the border ends the game (default)\n"
        "  --speed N         starting speed level, 1 (relaxed) to 5 (blazing)\n"
        "  --width N         board width in cells  (10-60, default 24)\n"
        "  --height N        board height in cells (8-40,  default 16)\n"
        "  --highscore PATH  high-score file (default snake_highscore.txt)\n"
        "  --self-test       run the game-logic test suite and exit\n"
        "  --help            show this help\n\n"
        "In game: WASD / arrow keys move, P or Space pauses, M toggles\n"
        "wrap/walls, 1-5 set speed, R restarts, Q or Esc quits.\n",
        program);
}

bool parseIntArg(const std::string& text, int& value) {
    try {
        std::size_t used = 0;
        value = std::stoi(text, &used);
        return used == text.size();
    } catch (...) {
        return false;
    }
}

unsigned freshSeed() {
    const auto now = std::chrono::steady_clock::now().time_since_epoch().count();
    std::random_device rd;
    return static_cast<unsigned>(now) ^ (rd() << 1);
}

}  // namespace

int main(int argc, char** argv) {
    snake::Config config;
    std::string highScorePath = "snake_highscore.txt";

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto valueAfter = [&](const std::string& name, std::string& out) -> bool {
            if (arg == name) {
                if (i + 1 >= argc) return false;
                out = argv[++i];
                return true;
            }
            if (arg.rfind(name + "=", 0) == 0) {
                out = arg.substr(name.size() + 1);
                return true;
            }
            return false;
        };

        std::string value;
        if ((arg == "--speed" || arg == "--width" || arg == "--height" ||
             arg == "--highscore") && i + 1 >= argc) {
            std::fprintf(stderr, "Missing value for %s\n\n", arg.c_str());
            printUsage(argv[0]);
            return 2;
        }
        if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--self-test") {
            return selftest::run();
        } else if (arg == "--wrap") {
            config.mode = Mode::Wrap;
        } else if (arg == "--walls") {
            config.mode = Mode::Walls;
        } else if (valueAfter("--speed", value)) {
            if (!parseIntArg(value, config.speedLevel)) {
                std::fprintf(stderr, "Invalid --speed value: %s\n", value.c_str());
                return 2;
            }
        } else if (valueAfter("--width", value)) {
            if (!parseIntArg(value, config.width)) {
                std::fprintf(stderr, "Invalid --width value: %s\n", value.c_str());
                return 2;
            }
        } else if (valueAfter("--height", value)) {
            if (!parseIntArg(value, config.height)) {
                std::fprintf(stderr, "Invalid --height value: %s\n", value.c_str());
                return 2;
            }
        } else if (valueAfter("--highscore", value)) {
            highScorePath = value;
        } else {
            std::fprintf(stderr, "Unknown option: %s\n\n", arg.c_str());
            printUsage(argv[0]);
            return 2;
        }
    }

    config.width = std::clamp(config.width, 10, 60);
    config.height = std::clamp(config.height, 8, 40);
    config.speedLevel = std::clamp(config.speedLevel, 1, 5);
    config.seed = freshSeed();

    Terminal terminal;
    if (!terminal.init()) {
        std::fprintf(stderr,
                     "Emerald Snake needs an interactive terminal.\n"
                     "Tip: run `%s --self-test` to verify the game logic headlessly.\n",
                     argv[0]);
        return 2;
    }

    Game game(config);
    int highScore = snake::loadHighScore(highScorePath);
    bool newRecord = false;
    bool running = true;

    auto bankScore = [&]() {
        if (game.score() > highScore) {
            highScore = game.score();
            newRecord = true;
            snake::saveHighScore(highScorePath, highScore);
        }
    };

    render(game, highScore, newRecord);
    auto nextTick = std::chrono::steady_clock::now() +
                    std::chrono::milliseconds(game.tickMs());

    while (running) {
        const auto now = std::chrono::steady_clock::now();
        int timeoutMs = 50;
        if (!game.paused() && !game.over()) {
            timeoutMs = static_cast<int>(
                std::chrono::duration_cast<std::chrono::milliseconds>(nextTick - now)
                    .count());
            timeoutMs = std::clamp(timeoutMs, 0, 50);
        }

        const Key key = pollKey(timeoutMs);
        bool dirty = false;
        switch (key) {
            case Key::Up:    game.setDirection(Direction::Up); break;
            case Key::Down:  game.setDirection(Direction::Down); break;
            case Key::Left:  game.setDirection(Direction::Left); break;
            case Key::Right: game.setDirection(Direction::Right); break;
            case Key::Pause:
                if (!game.over()) { game.togglePause(); dirty = true; }
                break;
            case Key::Quit: running = false; break;
            case Key::Restart:
                bankScore();
                game.reset(freshSeed());
                newRecord = false;
                dirty = true;
                nextTick = std::chrono::steady_clock::now() +
                           std::chrono::milliseconds(game.tickMs());
                break;
            case Key::ToggleMode:
                game.setMode(game.mode() == Mode::Wrap ? Mode::Walls : Mode::Wrap);
                dirty = true;
                break;
            case Key::Faster: game.setSpeedLevel(game.speedLevel() + 1); dirty = true; break;
            case Key::Slower: game.setSpeedLevel(game.speedLevel() - 1); dirty = true; break;
            case Key::Speed1: game.setSpeedLevel(1); dirty = true; break;
            case Key::Speed2: game.setSpeedLevel(2); dirty = true; break;
            case Key::Speed3: game.setSpeedLevel(3); dirty = true; break;
            case Key::Speed4: game.setSpeedLevel(4); dirty = true; break;
            case Key::Speed5: game.setSpeedLevel(5); dirty = true; break;
            case Key::None: case Key::Other: break;
        }

        if (!game.paused() && !game.over() &&
            std::chrono::steady_clock::now() >= nextTick) {
            game.step();
            if (game.over()) bankScore();
            dirty = true;
            // Schedule from now (not nextTick += …) so a hiccup never
            // causes a burst of catch-up steps.
            nextTick = std::chrono::steady_clock::now() +
                       std::chrono::milliseconds(game.tickMs());
        }

        if (dirty && running) render(game, highScore, newRecord);
    }

    bankScore();
    terminal.restore();
    std::printf("Thanks for playing! Final score %d · Best %d\n", game.score(),
                std::max(highScore, game.score()));
    return 0;
}
