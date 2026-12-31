# Testing {#testing_page}

@ref module_core has unit tests, in [src/tests/unit](https://github.com/CuarzoSoftware/Core/tree/main/src/tests/unit). They use [GoogleTest](https://github.com/google/googletest) and are disabled by default.

## Building and Running

Install GoogleTest (`gtest-devel` in Fedora, `libgtest-dev` in Debian and Ubuntu, `gtest` in Arch) and `dbus-run-session`, and enable the `tests` option:

```bash
$ meson setup build -Dtests=enabled
$ meson compile -C build
$ meson test -C build --suite cz-core --print-errorlogs
```

If the build directory already exists, enable them with `meson configure build -Dtests=enabled`. From the [Cuarzo](https://github.com/CuarzoSoftware/Cuarzo) repository, which builds all the projects, the option is `-Dcz-core:tests=enabled`.

There's one program for each file. To run only one, or only some of its tests:

```bash
$ meson test -C build --list
$ meson test -C build signal
$ meson test -C build signal --test-args='--gtest_filter=Signal.Owners*'
```

## Sanitizers

To also look for memory errors, leaks and undefined behavior, use another build directory:

```bash
$ meson setup build-sanitizers -Dtests=enabled --buildtype=debugoptimized -Db_sanitize=address,undefined
$ meson test -C build-sanitizers --suite cz-core --print-errorlogs
```

With GCC this needs `libasan` and `libubsan`, which are separate packages in Fedora. With Clang, put `CXX=clang++` before `meson setup` and add `-Db_lundef=false`.

## Notes

- The D-Bus tests run in a bus of their own, never in the one of your session.
- The `abi` test fails when the size of a public class changes, because that breaks the apps already built with the library.
- The tests also run on GitHub after each merge to `main`.
