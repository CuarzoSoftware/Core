# One program for each file, so they run in parallel and a crash doesn't hide the other results
foreach name : ['abi', 'animations', 'config', 'date', 'files', 'keymap', 'loop', 'object', 'signal', 'system', 'timers', 'types', 'worker']
    test(
        name,
        executable(
            'cz-core-test-' + name,
            sources : [name + '.cpp', 'main.cpp'],
            dependencies : [cz_core_dep, gtest_dep],
            install : false),
        protocol : 'gtest',
        timeout : 120)
endforeach

# In a bus of its own, never the user's session
dbus_test = executable(
    'cz-core-test-dbus',
    sources : ['dbus.cpp', 'main.cpp'],
    dependencies : [cz_core_dep, gtest_dep],
    install : false)

dbus_run_session = find_program('dbus-run-session', required : get_option('tests'))

if dbus_run_session.found()
    test(
        'dbus',
        dbus_run_session,
        args : ['--config-file=' + meson.current_source_dir() / 'bus.conf', '--', dbus_test],
        env : ['CZ_TESTS_PRIVATE_BUS=1'],
        timeout : 120)
endif
