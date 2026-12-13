#!/bin/sh
# Exercise the standalone C++14 preprocessing rules from WG21 N3781.
set -eu

xcpp=${1:-./src/xcpp}
if [ "$#" -ne 0 ]; then
    shift
fi
LC_ALL=C
export LC_ALL

actual=$("$xcpp" -P "$@" -+ -V201402L - <<'INPUT'
#define STRINGIZE(x) #x
#define PASTE(a, b) a ## b
#ifdef __STDCPP_DEFAULT_NEW_ALIGNMENT__
#error C++17 alignment macro appeared in C++14
#endif
#if __cplusplus != 201402L
#error wrong C++ version
#endif
#if 1'000'000 != 1000000 || 0'10 != 8 || 0xA'B != 171
#error wrong decimal, octal, or hexadecimal value
#endif
#if 0B10'10uLL != 10 || PASTE(0b1'0, 1) != 5
#error wrong binary value
#endif
#if 1llU != 1 || 1ULL != 1 || 1uL != 1 || 1Lu != 1
#error wrong integer suffix
#endif
#if '0' != 48
#error wrong character constant
#endif
STRINGIZE(1'2'3)
STRINGIZE(.1'2e+3)
STRINGIZE(0xA'B)
STRINGIZE(1'name)
STRINGIZE(name1'a')
STRINGIZE(u8R"(1'000)")
INPUT
)
expected=$(cat <<'OUTPUT'
"1'2'3"
".1'2e+3"
"0xA'B"
"1'name"
"name1'a'"
"u8R\"(1'000)\""
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected preprocessor output:\n%s\n' "$actual" >&2
    exit 1
fi

for literal in "1'u" "0x'F" "0b'1" "0b1'2" "1''2" 0b 0x 1lul 1lL 0b1uLl; do
    if printf '#if %s\n#endif\n' "$literal" |
            "$xcpp" -P "$@" -+ -V201402L - >/dev/null 2>&1; then
        printf 'Accepted invalid integer %s\n' "$literal" >&2
        exit 1
    fi
done

reject_binary()
{
    if printf '#if 0b10\n#endif\n' |
            "$xcpp" -P "$@" - >/dev/null 2>&1; then
        printf 'Accepted binary integer in mode %s\n' "$*" >&2
        exit 1
    fi
}

reject_binary "$@" -+ -V201103L
reject_binary "$@" -V201112L
