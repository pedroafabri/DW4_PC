#pragma once

#include "form_file.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace dw4::update {

// The installed Windows client only. Everything downloaded stays in memory
// until the start of the game (before_start) or a normal exit accepts a
// complete, verified update.
class WindowsUpdater {
public:
    ~WindowsUpdater();
    // `figure`: a file of the running release that the program folder lacks
    // (the extra form's model); it comes in before the look for an update.
    void start(std::string release, const game::FormFile* figure = nullptr);
    // The look for an update, and why that file did not come.
    std::string status() const;
    bool ready() const;
    // That file's checked bytes, once.
    std::vector<std::uint8_t> take_figure();
    void finish(bool apply);

    // The update before the game runs. Asked every frame of its screen:
    // `play` starts the game (nothing new, no answer from GitHub in time, a
    // folder without write access, a failure, or the player's `skip`; a
    // running download goes on for the normal exit), `restart` has installed
    // the update: restart() and end this process.
    enum class Start { wait, play, restart };
    Start before_start(std::chrono::steady_clock::duration waited, bool skip);
    bool checking() const { return checking_.load(); }
    // The download's part that is here, 0 to 1; below 0 while there is none.
    double progress() const;
    // The installed game with this process's command line.
    bool restart() const;

private:
    friend struct WindowsUpdaterTest;
    void report(std::string message);
    void get_figure(const game::FormFile& figure, const std::function<std::string()>& download);
    mutable std::mutex mutex_;
    std::string message_, figure_problem_;
    std::atomic<bool> checking_{false};
    std::atomic<std::size_t> received_{0}, expected_{0}; // (expected_: 0 until there is a newer release)
    std::atomic<bool> writable_{true};
    bool installed_ = false;
    std::jthread worker_;
    std::filesystem::path root_;
    std::array<std::uint32_t, 5> image_{};
    std::string release_;
    std::vector<std::pair<std::string, std::string>> files_;
    std::vector<std::uint8_t> figure_; // (the worker's until figure_ready_)
    std::atomic<bool> figure_ready_{false};
};

// The start of a game that restart() began: waits until the old process has
// let go of the log and the saves. True then: this start looks for no update
// before the game runs, so a release can never restart itself in a circle.
bool started_by_update();

} // namespace dw4::update
