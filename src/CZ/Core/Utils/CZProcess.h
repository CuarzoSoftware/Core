#ifndef CZPROCESS_H
#define CZPROCESS_H

#include <CZ/Core/Cuarzo.h>
#include <string>
#include <vector>

/**
 * @brief Launching processes.
 */
class CZ::CZProcess
{
public:
    /**
     * @brief Starts a detached process (an app, a helper command, ...) without blocking.
     *
     * It's spawned from a background thread (vfork-like posix_spawn, never a fork() of the
     * caller, which can take long for processes with large GPU mappings), in its own session,
     * reparented to init (never the caller's zombie), with default signal handlers and mask and
     * only the standard file descriptors inherited. Its output goes where the caller's does.
     *
     * @param argv The program (searched in PATH) and its arguments.
     * @param env Environment variables to set for it ("NAME=value"), besides the caller's ones.
     * @return false if @p argv is empty, otherwise true (whether it actually started isn't known).
     */
    static bool SpawnDetached(std::vector<std::string> argv, std::vector<std::string> env = {}) noexcept;

    /// How a program run with Run() ended.
    struct Result
    {
        /// What it exited with, -1 if it couldn't be started, was killed by a signal or took too long.
        int status { -1 };

        /// What it wrote to its standard output, also if it failed.
        std::string output;

        /// Whether it exited with 0.
        bool ok() const noexcept { return status == 0; }
    };

    /**
     * @brief Runs a program and waits for it to end, reading its output. **It blocks**: not for the main
     *        thread, use it in a CZWorker.
     *
     * Its standard input is empty and its errors are discarded. It gets no other file descriptors, and the
     * default signal handlers and mask. For programs whose output is parsed, `LC_ALL=C` in @p env gets it
     * untranslated.
     *
     * @param argv The program (searched in PATH) and its arguments.
     * @param env Environment variables to set for it ("NAME=value"), besides the caller's ones.
     * @param timeoutMs It's killed if it takes longer (or keeps its output open). 0: waits forever.
     */
    static Result Run(const std::vector<std::string> &argv, const std::vector<std::string> &env = {}, UInt32 timeoutMs = 0) noexcept;

    /// Where @p program is in PATH, empty if it isn't there or can't be run.
    static std::string Find(const std::string &program) noexcept;
};

#endif // CZPROCESS_H
