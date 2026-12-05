CDPATH= cd '/Users/gpicchiarelli/Documents/GlifiStore' && exec '/opt/homebrew/bin/cmake' '-E' 'env' 'TSAN_OPTIONS=halt_on_error=1' '/opt/homebrew/bin/ctest' '--preset' 'tsan'
