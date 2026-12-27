/opt/homebrew/bin/cmake -E env ASAN_OPTIONS=halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 /opt/homebrew/bin/ctest --preset sanitizers
