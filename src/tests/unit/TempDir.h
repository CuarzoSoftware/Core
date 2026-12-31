#ifndef TEMPDIR_H
#define TEMPDIR_H

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

// A folder that's removed at the end
struct TempDir
{
    TempDir()
    {
        std::string name { std::filesystem::temp_directory_path() / "cz-core-test-XXXXXX" };
        path = mkdtemp(name.data());
    }

    ~TempDir() { std::filesystem::remove_all(path); }
    std::filesystem::path path;
};

// An environment variable, as it was at the end. nullptr: not set
struct TempEnv
{
    TempEnv(const char *name, const char *value) : name(name)
    {
        if (const char *old { getenv(name) })
            previous = old;

        if (value)
            setenv(name, value, 1);
        else
            unsetenv(name);
    }

    ~TempEnv()
    {
        if (previous)
            setenv(name.c_str(), previous->c_str(), 1);
        else
            unsetenv(name.c_str());
    }

    std::string name;
    std::optional<std::string> previous;
};

#endif // TEMPDIR_H
