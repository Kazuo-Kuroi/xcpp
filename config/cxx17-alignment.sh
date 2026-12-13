#!/bin/sh
# Print the C++17 default-new alignment literal reported by the target compiler.
defines=$("$@" -std=c++17 -E -dM -x c++ - </dev/null 2>/dev/null) || exit 1
printf '%s\n' "$defines" | awk '
    $1 == "#define" && $2 == "__STDCPP_DEFAULT_NEW_ALIGNMENT__" && NF == 3 &&
        $3 ~ /^(0[xX][0-9a-fA-F](\047?[0-9a-fA-F])*|0[bB][01](\047?[01])*|[0-9](\047?[0-9])*)([uU]([lL]|ll|LL)?|([lL]|ll|LL)[uU]?)?$/ {
        print $3
        found = 1
        exit
    }
    END { if (!found) exit 1 }
'
