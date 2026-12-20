#!/bin/sh
# Exercise C++17 mode selection and lexical differences from C++14.
set -eu

xcpp=${1:-./src/xcpp}
if [ "$#" -ne 0 ]; then
    shift
fi
if [ "$#" -eq 0 ]; then
    set -- -+ -V201703L
fi
LC_ALL=C
export LC_ALL

actual=$("$xcpp" -P "$@" - <<'INPUT'
%:define VALUE 17
#define STRINGIZE(x) #x
#define PASTE(a,b) a ## b
#if __cplusplus != 201703L || VALUE != 17
#error incorrect C++17 mode
#endif
#if u8'A' != 65 || u8'\101' != 65 || u8'\x41' != 65 || u8'\u0041' != 65
#error incorrect UTF-8 character value
#endif
#if PASTE(u8, 'A') != 65
#error token paste did not produce a UTF-8 character literal
#endif
STRINGIZE(u8'\n')
STRINGIZE(PASTE(0x1p+2,f))
PASTE(0x1p+2,f)
STRINGIZE(??=)
R"(??=)"
R"(a\
b)"
#line 010 "virtual.cpp"
#if __LINE__ != 10
#error #line did not use decimal
#endif
__FILE__
#define DECIMAL_LINE 09
#line DECIMAL_LINE
__LINE__
INPUT
)
expected=$(cat <<'OUTPUT'
"u8'\\n'"
"PASTE(0x1p+2,f)"
0x1p+2f
"??="
R"(??=)"
R"(a\
b)"
"virtual.cpp"
9
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected C++17 preprocessor output:\n%s\n' "$actual" >&2
    exit 1
fi

# C++17 [cpp.line] uses the decimal digit-sequence grammar.
"$xcpp" -P -W0 "$@" - >/dev/null <<'INPUT'
#define LINE 00'09
#line LINE "separated.cpp"
#if __LINE__ != 9
#error separated line number with leading zeroes must be decimal
#endif
#line 001'000
#if __LINE__ != 1000
#error valid separated line number
#endif
#line 00'0'1
#if __LINE__ != 1
#error multiple separators among leading zeroes
#endif
INPUT


actual=$("$xcpp" -P -W0 "$@" - <<'INPUT'
#define LEAD _Pragma("message(\"leading\")")
#define TAIL _Pragma("message(\"trailing\")")
#define LOCATION LEAD 70 "virtual.cpp" TAIL
#line LOCATION
__LINE__ __FILE__
#line 80 LEAD "modified.cpp" TAIL
__LINE__ __FILE__
#line 90 TAIL
__LINE__ __FILE__
INPUT
)
expected=$(cat <<'OUTPUT'
#pragma message("leading")
#pragma message("trailing")
70 "virtual.cpp"
#pragma message("leading")
#pragma message("trailing")
80 "modified.cpp"
#pragma message("trailing")
90 "modified.cpp"
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | awk 'NF {$1=$1; print}')" != "$expected" ]; then
    printf 'Unexpected pragma expansion in #line operands:\n%s\n' "$actual" >&2
    exit 1
fi

for literal in "u8'ab'" "u8'\u00E9'" "u8'A'_tag" 0x1p+2; do
    if printf '#if %s\n#endif\n' "$literal" |
            "$xcpp" -P "$@" - >/dev/null 2>&1; then
        printf 'Accepted invalid C++17 #if operand %s\n' "$literal" >&2
        exit 1
    fi
done

for literal in "u8'\x100'" "u8'\400'" "u8'\xFFFFFFFFFFFFFFFFFFFFFFFFF'"; do
    if printf '#if 0 && %s\n#endif\n' "$literal" |
            "$xcpp" -P "$@" - >/dev/null 2>&1; then
        printf 'Accepted an out-of-range UTF-8 escape in a short-circuited operand: %s\n' "$literal" >&2
        exit 1
    fi
done

actual=$(printf '??=define VALUE 17\nVALUE\n' | "$xcpp" -P "$@" -3 -)
if [ "$(printf '%s' "$actual" | tr -d '[:space:]')" != 17 ]; then
    printf 'Explicit trigraph handling failed.\n' >&2
    exit 1
fi

actual=$("$xcpp" -P "$@" - <<'INPUT'
#define HERE __LINE__
#define ID(x) x
#define STRINGIZE(x) #x
#define PASTE(a,b) a ## b
__LINE__ \
__LINE__
HERE \
HERE
ID(__LINE__ \
   __LINE__)
__LINE__ /* spans the
           comment */ __LINE__
__LINE__ /* starts here \
 and closes on this line */ __LINE__
__LINE__ R"(a
b)" __LINE__ \
__LINE__
#if __LINE__ != 18 || \
    __LINE__ != 19
#error incorrect __LINE__ in a spliced directive
#endif
STRINGIZE(__LINE__ \
    __LINE__)
PASTE(__LI, NE__) \
__LINE__
#line 100 "virtual.cpp"
__LINE__ \
__LINE__
ID(
    HERE)
INPUT
)
expected=$(cat <<'OUTPUT'
5 6
7 8
9 10
11 12
13 14
15 R"(a
b)" 16 17
"__LINE__ __LINE__"
24 25
100 101
103
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed -e '/^[[:space:]]*$/d' -e 's/[[:blank:]][[:blank:]]*/ /g')" != "$expected" ]; then
    printf 'Unexpected line numbers after line splicing:\n%s\n' "$actual" >&2
    exit 1
fi

"$xcpp" -P "$@" - >/dev/null <<'INPUT'
#define ONLY(...) 1
#define FIXED(a, ...) a
#if ONLY() != 1 || FIXED(2,) != 2
#error valid empty variadic argument
#endif
#if ! (true and not false) || 0xffffffffffffffff < 0
#error alternative operators and unsigned hexadecimal constants
#endif
#if 18446744073709551615ULL != 0xffffffffffffffff
#error valid unsigned decimal constant
#endif
INPUT

check_plain_char()
{
    expected=$1
    shift
    "$xcpp" -P -W0 "-DEXPECT_CHAR_UNSIGNED=$expected" "$@" - >/dev/null <<'INPUT'
#if EXPECT_CHAR_UNSIGNED
# if '\xff' != 255 || u8'\xff' != 255 || '\200' != 128
#  error incorrect unsigned char values
# endif
# if ('\0' - 1) < 0 || (u8'\0' - 1) < 0
#  error incorrect unsigned char arithmetic
# endif
#else
# if '\xff' != -1 || u8'\xff' != -1 || '\200' != -128
#  error incorrect signed char values
# endif
# if ('\0' - 1) >= 0 || (u8'\0' - 1) >= 0
#  error incorrect signed char arithmetic
# endif
#endif
INPUT
}

if [ -n "${XCPP_EXPECT_CHAR_UNSIGNED:-}" ]; then
    check_plain_char "$XCPP_EXPECT_CHAR_UNSIGNED" "$@"
fi
check_plain_char 0 "$@" -funsigned-char -fsigned-char
check_plain_char 1 "$@" -fsigned-char -funsigned-char

check_wide_char()
{
    width=$1
    unsigned=$2
    shift 2
    "$xcpp" -P -W0 -e utf8 "-DEXPECT_WCHAR_BITS=$width" \
        "-DEXPECT_WCHAR_UNSIGNED=$unsigned" "$@" - >/dev/null <<'INPUT'
#if ((L'A' - 66) < 0) == EXPECT_WCHAR_UNSIGNED
#error incorrect wchar_t arithmetic
#endif
#if EXPECT_WCHAR_BITS == 16
# if EXPECT_WCHAR_UNSIGNED
#  if L'\xFFFF' != 65535U
#   error incorrect unsigned 16-bit wchar_t value
#  endif
# elif L'\xFFFF' != -1 || L'\x8000' != -32768
#  error incorrect signed 16-bit wchar_t value
# endif
#else
# if EXPECT_WCHAR_UNSIGNED
#  if L'\xFFFFFFFF' != 4294967295U
#   error incorrect unsigned 32-bit wchar_t value
#  endif
# elif L'\xFFFFFFFF' != -1 || L'\x80000000' != (-2147483647 - 1)
#  error incorrect signed 32-bit wchar_t value
# endif
# if L'𐐀' != L'\U00010400'
#  error supplementary UTF-8 wide literal must match its UCN spelling
# endif
#endif
INPUT
}

if [ -n "${XCPP_EXPECT_WCHAR_BITS:-}" ]; then
    check_wide_char "$XCPP_EXPECT_WCHAR_BITS" "$XCPP_EXPECT_WCHAR_UNSIGNED" "$@"
fi
check_wide_char 16 1 "$@" -fshort-wchar

# A constant-expression can contain a comma inside parentheses or in the
# full expression between ? and :.
"$xcpp" -P -W0 "$@" - >/dev/null <<'INPUT'
#if (0, 1, 2) != 2 || (0U, -1) >= 0 || (0, 1U) - 2 < 0
#error comma associativity or result type
#endif
#if (1 ? 0, 2 : 3) != 2 || (0 ? 0, 2 : 3) != 3
#error comma in the middle operand of a conditional
#endif
#if (1 ? 0 ? 1 : 2, 3 ? 4 : 5 : 6) != 4
#error comma precedence with nested conditionals
#endif
#if (1 ? 7 : 0 ? 1 / 0 : 2) != 7 || (0 ? 7 : 0 ? 1 : 2) != 2
#error unparenthesized conditionals must group right-to-left
#endif
#if (0 ? 1 / 0, 1U : -1) < 0 || (0 && (1 / 0, 1))
#error comma result type or short-circuiting
#endif
INPUT

reject_cpp17_input()
{
    input=$1
    shift
    if printf '%s\n' "$input" | "$xcpp" -P "$@" - >/dev/null 2>&1; then
        printf 'Accepted invalid C++17 input:\n%s\n' "$input" >&2
        exit 1
    fi
}

reject_cpp17_input "$(cat <<'INPUT'
#if 0 && L'\x10000'
#endif
INPUT
)" "$@" -W0 -fshort-wchar
reject_cpp17_input "$(cat <<'INPUT'
#if 0 && L'\U00010400'
#endif
INPUT
)" "$@" -W0 -fshort-wchar

actual=$(printf '#define NUMBER\00017\nNUMBER\000__LINE__\n' |
    "$xcpp" -P -W0 "$@" -)
if [ "$(printf '%s\n' "$actual" | awk 'NF {print $1, $2}')" != '17 2' ]; then
    printf 'An embedded NUL interrupted the physical source line.\n' >&2
    exit 1
fi

reject_cpp17_input '#if 0, 1
#endif' "$@" -W0
reject_cpp17_input '#if 1 ? 0, : 2
#endif' "$@" -W0
reject_cpp17_input '#if 1 ? 2 ) : 3
#endif' "$@" -W0
reject_cpp17_input '#if 0
#elif 1 || (1 ? 2 ) + 3 : 4)
#endif' "$@" -W0
reject_cpp17_input '#if (1 ? 2)
#endif' "$@" -W0
reject_cpp17_input '#if 1 ? (2 : 3) : 4
#endif' "$@" -W0

# Conditional syntax in an excluded group is ignored.
"$xcpp" -P -W0 "$@" - >/dev/null <<'INPUT'
#if 0
# if 1 ? 2 ) : 3
# endif
#endif
#if 1
#elif 1 ? 2 ) : 3
#endif
INPUT

reject_cpp17_input '#if (1 / 0, 1)
#endif' "$@" -W0

reject_cpp17_input 'before
/* unterminated' "$@" -W0

reject_cpp17_input '#define and 1' "$@"
reject_cpp17_input '#undef not' "$@"
reject_cpp17_input '#define F(or) or' "$@"
reject_cpp17_input '#ifdef xor
#endif' "$@"
reject_cpp17_input '#if defined(bitand)
#endif' "$@"
reject_cpp17_input '#define F(a, ...) a
F(1)' "$@"
reject_cpp17_input '#if 9223372036854775808
#endif' "$@"
reject_cpp17_input '#if 0 && 18446744073709551616ULL
#endif' "$@"

reject_cpp17_input "#line 12'x" "$@" -W0
reject_cpp17_input "#line 1''2" "$@" -W0
reject_cpp17_input "#line 0'0" "$@" -W0
reject_cpp17_input "#line 2'147'483'648" "$@" -W0
reject_cpp17_input '#line 42 "file"_suffix' "$@"
reject_cpp17_input '#line 42 u8"file"' "$@"
reject_cpp17_input '#line 42 R"(file)"' "$@"

reject_cpp17_input '#if 9223372036854775807LL * 2
#endif' "$@"
reject_cpp17_input '#if (-9223372036854775807LL - 1) * -1
#endif' "$@"
reject_cpp17_input '#if (-9223372036854775807LL - 1) / -1
#endif' "$@"
reject_cpp17_input '#if (-9223372036854775807LL - 1) % -1
#endif' "$@"
reject_cpp17_input '#if -(-9223372036854775807LL - 1)
#endif' "$@"
reject_cpp17_input '#if 9223372036854775807LL + 1
#endif' "$@"
reject_cpp17_input '#if (-9223372036854775807LL - 1) - 1
#endif' "$@"

"$xcpp" -P "$@" - >/dev/null <<'INPUT'
#if (-3037000499LL * -3037000499LL) != 9223372030926249001LL
#error valid signed multiplication
#endif
#if -4611686018427387904LL * 2 != (-9223372036854775807LL - 1)
#error valid signed minimum
#endif
#if 0 && ((-9223372036854775807LL - 1) / -1)
#error short-circuited overflow
#endif
#if 1 || (9223372036854775807LL * 2)
#else
#error short-circuited multiplication
#endif
INPUT

"$xcpp" -P "$@" - >/dev/null <<'INPUT'
#if (1ULL << 63) != 9223372036854775808ULL || (8 >> 2) != 2
#error valid shifts
#endif
#if 0 && (1 << -1)
#error short-circuited left shift
#endif
#if !(1 || (1U >> 64))
#error short-circuited right shift
#endif
#if 1 << -1
#error negative shift count fallback
#endif
#if 1U >> 64
#error oversized shift count fallback
#endif
INPUT

actual=$(printf '\357\273\277#define NUMBER 7\nNUMBER' |
    "$xcpp" -P "$@" -e utf8 -)
if [ "$(printf '%s' "$actual" | tr -d '[:space:]')" != 7 ]; then
    printf 'Failed to normalize a UTF-8 BOM or missing final newline.\n' >&2
    exit 1
fi

actual=$(printf '#define VALUE \\\r17\r\nVALUE __LINE__\r' |
    "$xcpp" -P -W0 "$@" -)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d; s/^[[:space:]]*//; s/[[:blank:]][[:blank:]]*/ /g')" != '17 3' ]; then
    printf 'Failed to process mixed physical line endings and a splice.\n' >&2
    exit 1
fi

actual=$(printf 'R"(a\\\rb\r\nc)"\r__LINE__\r' |
    "$xcpp" -P -W0 "$@" -)
expected=$(printf 'R"(a\\\nb\nc)"\n4')
if [ "$actual" != "$expected" ]; then
    printf 'Failed to preserve the raw-string backslash or physical line count.\n' >&2
    exit 1
fi

(
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT
    printf '\357\273\277\357\273\277#define NUMBER 7\nNUMBER\n' > "$scratch/double.cpp"
    "$xcpp" -P "$@" -e utf8 "$scratch/double.cpp" > "$scratch/file.out"
    cat "$scratch/double.cpp" | "$xcpp" -P "$@" -e utf8 - > "$scratch/pipe.out"
    if ! cmp -s "$scratch/pipe.out" "$scratch/file.out" ||
            ! LC_ALL=C grep -Fq "$(printf '\357\273\277#define NUMBER 7')" "$scratch/file.out"; then
        printf 'A UTF-8 source should consume exactly one leading BOM.\n' >&2
        exit 1
    fi
)

check_source_encoding()
{
    encoding=$1
    bytes=$2
    shift 2

    actual=$(
        printf '#define Q(x) #x\r\n//%s\r#define A \\\r\n17\rA __LINE__\r"%s"\rR"(%s)"\rQ("%s")\n' \
            "$bytes" "$bytes" "$bytes" "$bytes" |
            "$xcpp" -P -W0 "$@" -e "$encoding" -
    )
    expected=$(printf '17 5\n"%s"\nR"(%s)"\n"\\"%s\\""\n' "$bytes" "$bytes" "$bytes")
    if [ "$(printf '%s\n' "$actual" | sed '1s/[[:blank:]][[:blank:]]*/ /g')" != "$expected" ]; then
        printf 'Unexpected literal text or line numbers in %s input.\n' "$encoding" >&2
        exit 1
    fi
}

# The same character (U+8868) in each encoding. The Shift-JIS trail byte
# is 0x5c, including immediately before the CR on the comment line.
check_source_encoding euc_jp "$(printf '\311\275')" "$@"
check_source_encoding sjis "$(printf '\225\\')" "$@"
check_source_encoding gb2312 "$(printf '\261\355')" "$@"

check_legacy_ucn()
{
    encoding=$1
    bytes=$2
    ucn=$3
    shift 3

    actual=$(cat <<INPUT | "$xcpp" -P -W0 "$@" -e "$encoding" -
#define $bytes 23
#if $ucn != 23 || U'$bytes' != U'$ucn' || u'$bytes' != u'$ucn' || L'$bytes' != L'$ucn'
#error legacy source character did not match its UCN
#endif
#define F($bytes) $ucn
F(19)
#undef $ucn
#define $ucn 37
$bytes
INPUT
)
    if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$(printf '19\n37')" ]; then
        printf 'Unexpected macro expansion in %s input.\n' "$encoding" >&2
        exit 1
    fi
}

if [ "${XCPP_EXPECT_LEGACY_UCN:-}" = 1 ]; then
    check_legacy_ucn euc_jp "$(printf '\311\275')" '\u8868' "$@"
    check_legacy_ucn euc_jp "$(printf '\217\260\241')" '\u4e02' "$@"
    check_legacy_ucn sjis "$(printf '\225\\')" '\u8868' "$@"
    check_legacy_ucn sjis "$(printf '\266')" '\uff76' "$@"
    check_legacy_ucn gb2312 "$(printf '\261\355')" '\u8868' "$@"

    sjis=$(printf '\225\\')
    actual=$(printf '#define S(x) #x\nS(%sR"(x")\n' "$sjis" |
        "$xcpp" -P -W0 "$@" -e sjis - | sed '/^[[:space:]]*$/d')
    if [ "$actual" != "$(printf '"%sR\\"(x\\""\n' "$sjis")" ]; then
        printf 'A Shift-JIS identifier was split at its trail byte.\n' >&2
        exit 1
    fi
fi

actual=$("$xcpp" -P "$@" - <<'INPUT'
#
#define DO_PRAGMA(x) _Pragma(#x)
DO_PRAGMA(message("xcpp audit"))
#if 0
#error skipped directive
#elif 1
active_branch
#else
#error wrong branch
#endif
INPUT
)
expected=$(printf '#pragma message("xcpp audit")\nactive_branch')
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected pragma or conditional output:\n%s\n' "$actual" >&2
    exit 1
fi

reject_cpp17_input '#if U'\''\uD800'\''
#endif' "$@"
reject_cpp17_input '#if U\u0041
#endif' "$@"
reject_cpp17_input 'R"abcdefghijklmnopq(a)abcdefghijklmnopq"' "$@"
reject_cpp17_input 'R"$(a)$"' "$@"

actual=$(printf '%s\n' 'R"abcdefghijklmnop(a)abcdefghijklmnop"' |
    "$xcpp" -P "$@" -)
if [ "$actual" != 'R"abcdefghijklmnop(a)abcdefghijklmnop"' ]; then
    printf 'Failed to recognize a valid 16-character raw string delimiter.\n' >&2
    exit 1
fi

actual=$(cat <<'INPUT' | "$xcpp" -P "$@" -
R"_%9(a)_%9"
R"'"(a)'""
R"($)"
INPUT
)
expected=$(cat <<'OUTPUT'
R"_%9(a)_%9"
R"'"(a)'""
R"($)"
OUTPUT
)
if [ "$actual" != "$expected" ]; then
    printf 'Unexpected raw string delimiter or content handling:\n%s\n' "$actual" >&2
    exit 1
fi

reject_cpp17_input '#error required diagnostic' "$@"

"$xcpp" -P -W0 "$@" - >/dev/null <<'INPUT'
#if (0 ? (1 ? 1 / 0 : 1 / 0) : 7) != 7
#error nested conditional in a skipped true branch
#endif
#if (1 ? 7 : (0 ? 1 / 0 : 1 / 0)) != 7
#error nested conditional in a skipped false branch
#endif
#if (0 ? 2 : 1 ? 7 : 1 / 0) != 7
#error right-associative conditional expression
#endif
#if 0 && (1 ? 1 / 0 : 1 / 0)
#error conditional in a skipped logical operand
#endif
#if (1 ? -1 : (0 ? 3U : 4)) != 18446744073709551615ULL
#error unsigned conversion from an unevaluated branch
#endif
#if (u'\xffff' + -65536 < 0) || (U'\xffffffff' + -4294967296LL < 0)
#error unsigned arithmetic with char16_t and char32_t
#endif
#if (1 ? -1 : u'A') != ~0U || (0 ? U'A' : -1) != ~0U
#error character literal signedness in an unevaluated branch
#endif
#if (~0U + 1) != 0 || (0U - 1) != ~0U || (-1U) != ~0U
#error unsigned modular addition, subtraction, and negation
#endif
#if ((~0U / 2 + 1) * 2) != 0 || (~0U * 2) != (~0U - 1)
#error unsigned modular multiplication
#endif
INPUT

"$xcpp" -P "$@" -e utf8 - >/dev/null <<'INPUT'
#if L'é' != L'\u00e9' || L'表' != L'\u8868'
#error UTF-8 wide character literals must match their UCN spellings
#endif
#if u'表' != u'\u8868' || U'𐐀' != U'\U00010400'
#error UTF-16 and UTF-32 character literal values
#endif
#if u'\x000000000000000000FFFF' != 65535 || U'\x0000000000000000FFFFFFFF' != 4294967295U
#error leading zeros must be accepted at the code-unit limit
#endif
INPUT

reject_cpp17_input "$(printf "#if L'\355\240\200'\n#endif\n")" "$@" -e utf8 -W0
reject_cpp17_input "$(printf "#if 0 && U'\300\257'\n#endif\n")" "$@" -e utf8 -W0

reject_cpp17_input "$(cat <<'INPUT'
#if 0 && u'\x10000'
#endif
INPUT
)" "$@" -W0
reject_cpp17_input "$(cat <<'INPUT'
#if 1 || U'\x100000000'
#endif
INPUT
)" "$@" -W0
reject_cpp17_input "$(cat <<'INPUT'
#if 0 ? U'\x10000000000000000' : 1
#endif
INPUT
)" "$@" -W0
reject_cpp17_input "$(cat <<'INPUT'
#if 0 && '\x'
#endif
INPUT
)" "$@" -W0

reject_cpp17_input '#if 1 ? (0 ? 7 : 1 / 0) : 8
#endif' "$@"

reject_cpp17_input "$(cat <<'INPUT'
#if 0 && 'a'_suffix
#endif
INPUT
)" "$@"
reject_cpp17_input "$(cat <<'INPUT'
#if 1 || u'ab'
#endif
INPUT
)" "$@"
reject_cpp17_input "$(cat <<'INPUT'
#if 1 ? 1 : u'\U00010400'
#endif
INPUT
)" "$@"

actual=$("$xcpp" -P "$@" - <<'INPUT'
_Pragma("/* leading */ message(\"// quoted /* text */\") // trailing")
_Pragma("message(/* middle */ \"second\")")
INPUT
)
expected=$(printf '#pragma message("// quoted /* text */")\n#pragma message( "second")')
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected comment handling in _Pragma:\n%s\n' "$actual" >&2
    exit 1
fi
reject_cpp17_input '_Pragma("/* unterminated")' "$@"

actual=$("$xcpp" -P -W0 "$@" - <<'INPUT'
#define NOTE(text) _Pragma(#text)
#if NOTE(message("active if")) 1
if_branch
#endif
#if 0
#elif NOTE(message("active elif")) 1
elif_branch
#elif NOTE(message("skipped elif")) 1
#error wrong branch
#endif
#if 0
# if NOTE(message("skipped group")) 1
# endif
#endif
#if 1 || (NOTE(message("short circuit")) 0)
short_circuit_branch
#endif
#define PRAGMA _Pragma
#if PRAGMA("message(\"macro alias\")") 1
alias_branch
#endif

#define VALUE 1
#pragma push_macro("VALUE")
#undef VALUE
#define VALUE 2
#define RESTORE _Pragma("pop_macro(\"VALUE\")")
#if RESTORE VALUE != 1
#error pragma must run before the next macro is read
#endif
#pragma push_macro("VALUE")
#undef VALUE
#define VALUE 2
#define RESTORE_AND_READ _Pragma("pop_macro(\"VALUE\")") VALUE
#if RESTORE_AND_READ != 2
#error a macro replacement must finish before its pragma executes
#endif
#if VALUE != 1
#error pragma effects must apply to the next expansion
#endif
#pragma push_macro("RESTORE_SELF")
#define RESTORE_SELF _Pragma("pop_macro(\"RESTORE_SELF\")") 1
#if !RESTORE_SELF
#error pragma must leave the rest of its expansion available
#endif
#ifdef RESTORE_SELF
#error pragma did not restore the undefined state
#endif
INPUT
)
expected=$(cat <<'OUTPUT'
#pragma message("active if")
if_branch
#pragma message("active elif")
elif_branch
#pragma message("short circuit")
short_circuit_branch
#pragma message("macro alias")
alias_branch
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected pragma expansion in conditional directives:\n%s\n' "$actual" >&2
    exit 1
fi

reject_cpp17_input '#define BAD _Pragma(123)
#if BAD 1
#endif' "$@" -W0
reject_cpp17_input '#if _Pragma("message(\"direct\")") 1
#endif' "$@" -W0

actual=$("$xcpp" -P "$@" - <<'INPUT'
_Pragma(u"message(\"utf-16\")")
_Pragma(U"message(\"utf-32\")")
_Pragma(u8"message(\"utf-8\")")
_Pragma(L"message(\"wide\")")
_Pragma(R"tag(message("raw )other with \\ slash"))tag")
_Pragma(LR"(message("wide raw"))")
_Pragma(uR"(message("utf-16 raw"))")
_Pragma(UR"(message("utf-32 raw"))")
#define DO_PRAGMA(x) _Pragma(x)
DO_PRAGMA(u8R"abcdefghijklmnop(message("utf-8 raw"))abcdefghijklmnop")
_Pragma(R"(message(/* across
lines */ "raw comment"))") after_pragma
INPUT
)
expected=$(cat <<'OUTPUT'
#pragma message("utf-16")
#pragma message("utf-32")
#pragma message("utf-8")
#pragma message("wide")
#pragma message("raw )other with \\ slash")
#pragma message("wide raw")
#pragma message("utf-16 raw")
#pragma message("utf-32 raw")
#pragma message("utf-8 raw")
#pragma message("raw comment")
after_pragma
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed -e '/^[[:space:]]*$/d' \
        -e 's/^#pragma message( *"/#pragma message("/' \
        -e 's/^ *after_pragma *$/after_pragma/')" != "$expected" ]; then
    printf 'Unexpected raw or prefixed pragma expansion:\n%s\n' "$actual" >&2
    exit 1
fi

reject_cpp17_input '_Pragma(u8"message(\"x\")"_tag)' "$@" -W0
reject_cpp17_input '_Pragma(R"tag(message("x"))tag"_tag)' "$@" -W0
reject_cpp17_input '_Pragma(R"(message(__has_include))")' "$@" -W0
reject_cpp17_input '_Pragma(R"(message("before")
unexpected)")' "$@" -W0

for input in '_Pragma' '_Pragma 7' 'ALIAS' 'FORWARD(ALIAS)' \
        'PRAGMA_AND_BARE'; do
    if diagnostics=$("$xcpp" -P "$@" -W0 - 2>&1 >/dev/null <<INPUT
#define ALIAS _Pragma
#define FORWARD(x) x
#define PRAGMA_AND_BARE _Pragma("message(\\"valid\\")") _Pragma
$input
INPUT
        ) || ! printf '%s\n' "$diagnostics" | grep -Fq \
            '_Pragma requires a parenthesized string literal'; then
        printf 'Expected a bare _Pragma diagnostic for %s.\n%s\n' \
            "$input" "$diagnostics" >&2
        exit 1
    fi
done

actual=$("$xcpp" -P -W0 "$@" - <<'INPUT'
#define TEXT "literal _Pragma"
#define RAW R"x(raw _Pragma)x"
#define STR(x) #x
#define DROP(x) ignored
#define ALIAS _Pragma
#define ID(x) x
head TEXT RAW tail
STR(_Pragma)
DROP(_Pragma)
#if 0
_Pragma
#endif
ALIAS
    ("message(\"across source lines\")")
ID(_Pragma)("message(\"operator from argument\")")
INPUT
)
expected=$(cat <<'OUTPUT'
head "literal _Pragma" R"x(raw _Pragma)x" tail
"_Pragma"
ignored
#pragma message("across source lines")
#pragma message("operator from argument")
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed -e '/^[[:space:]]*$/d' -e 's/^head  */head /' \
        -e 's/"  *R"/" R"/' -e 's/"  *tail$/" tail/')" != "$expected" ]; then
    printf 'Unexpected expansion around bare _Pragma checks:\n%s\n' "$actual" >&2
    exit 1
fi

(
    pragma_diag=$(mktemp)
    trap 'rm -f "$pragma_diag"' EXIT

    for context in source macro conditional; do
        case "$context" in
            source) check='left _Pragma("pop_macro(\"VALUE\")", _Pragma("pop_macro(\"VALUE\")")) right
unchanged VALUE' ;;
            macro) check='left BAD right
unchanged VALUE' ;;
            conditional) check='#if BAD == 2
unchanged VALUE
#endif' ;;
        esac
        if actual=$("$xcpp" -P -W0 "$@" - 2>"$pragma_diag" <<INPUT
#define VALUE 1
#pragma push_macro("VALUE")
#undef VALUE
#define VALUE 2
#define BAD _Pragma("pop_macro(\\"VALUE\\")", "extra") VALUE
$check
_Pragma("pop_macro(\\"VALUE\\")")
restored VALUE
INPUT
            ); then
            printf 'Accepted malformed _Pragma in %s.\n' "$context" >&2
            exit 1
        fi
        expected=$(printf 'unchanged 2\nrestored 1')
        case "$context" in
            source) expected=$(printf 'left right\n%s' "$expected") ;;
            macro) expected=$(printf 'left 2 right\n%s' "$expected") ;;
        esac
        if ! grep -Fq '_Pragma requires exactly one argument' "$pragma_diag" ||
                [ "$(printf '%s\n' "$actual" | awk 'NF {$1=$1; print}')" != "$expected" ]; then
            printf 'Unexpected _Pragma recovery in %s:\n%s\n' "$context" "$actual" >&2
            cat "$pragma_diag" >&2
            exit 1
        fi
    done
)
reject_cpp17_input '_Pragma()' "$@" -W0


(
    pragma_diag=$(mktemp)
    trap 'rm -f "$pragma_diag"' EXIT

    for context in source conditional; do
        if [ "$context" = source ]; then
            check='PAIR
restored VALUE
untouched KEEP'
        else
            check='#if PAIR VALUE == 1
restored VALUE
#endif
untouched KEEP'
        fi
        if actual=$("$xcpp" -P -W0 "$@" - 2>"$pragma_diag" <<INPUT
#define VALUE 1
#pragma push_macro("VALUE")
#undef VALUE
#define VALUE 2
#define KEEP 1
#pragma push_macro("KEEP")
#undef KEEP
#define KEEP 2
#define PAIR _Pragma((_Pragma("pop_macro(\\"KEEP\\")"), ")", 123)) _Pragma("pop_macro(\\"VALUE\\")")
$check
INPUT
            ); then
            printf 'Accepted a non-string _Pragma operand in %s.\n' "$context" >&2
            exit 1
        fi
        if ! grep -Fq 'Operand of _Pragma() is not a string literal' "$pragma_diag" ||
                [ "$(printf '%s\n' "$actual" | awk 'NF {$1=$1; print}')" != \
                    "$(printf 'restored 1\nuntouched 2')" ]; then
            printf 'Unexpected _Pragma operand recovery in %s:\n%s\n' "$context" "$actual" >&2
            cat "$pragma_diag" >&2
            exit 1
        fi
    done
)

(
    pragma_diag=$(mktemp)
    trap 'rm -f "$pragma_diag"' EXIT
    if actual=$("$xcpp" -P -W0 "$@" - 2>"$pragma_diag" <<'INPUT'
#define VALUE 1
#pragma push_macro("VALUE")
#undef VALUE
#define VALUE 2
#define BAD _Pragma("pop_macro(\"VALUE\") /* unterminated")
#define RECOVER BAD _Pragma("message(\"continued\")")
#if RECOVER VALUE == 2
unchanged VALUE
#endif
_Pragma("pop_macro(\"VALUE\")")
restored VALUE
INPUT
        ); then
        printf 'Accepted an unterminated comment in a conditional pragma.\n' >&2
        exit 1
    fi
    expected=$(printf '#pragma message("continued")\nunchanged 2\nrestored 1')
    if ! grep -Fq 'Unterminated comment in _Pragma operand' "$pragma_diag" ||
            [ "$(printf '%s\n' "$actual" | awk 'NF {$1=$1; print}')" != "$expected" ]; then
        printf 'Unexpected recovery from an invalid pragma body:\n%s\n' "$actual" >&2
        cat "$pragma_diag" >&2
        exit 1
    fi
)

for input in '#pragma message(__has_include)' \
        '#pragma message(__has_include("probe.h"))' \
        '#pragma message(ALIAS)' \
        '#pragma message(FORWARD(ALIAS))' \
        '_Pragma("message(__has_include)")' \
        '_Pragma("message(ALIAS)")'; do
    reject_cpp17_input "#define ALIAS __has_include
#define FORWARD(x) x
$input" "$@" -W0
done

actual=$("$xcpp" -P "$@" - <<'INPUT'
#define TEXT "__has_include"
#define STR(x) #x
#define DISCARD(x) "discarded"
#pragma message(TEXT)
#pragma message(STR(__has_include))
#pragma message(DISCARD(__has_include))
_Pragma("message(TEXT)") after_pragma
#pragma unknown __has_include
INPUT
)
expected=$(cat <<'OUTPUT'
#pragma message("__has_include")
#pragma message("__has_include")
#pragma message("discarded")
#pragma message("__has_include")
after_pragma
#pragma unknown __has_include
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed -e '/^[[:space:]]*$/d' \
        -e 's/^#pragma message( *"/#pragma message("/' -e 's/" *)$/")/' \
        -e 's/^ *after_pragma$/after_pragma/')" != "$expected" ]; then
    printf 'Unexpected message pragma expansion:\n%s\n' "$actual" >&2
    exit 1
fi

actual=$("$xcpp" -P "$@" - <<'INPUT'
#line 50 "mapped\\folder\"name.cpp"
__FILE__
#line 60 ""
__FILE__
#define MAPPED "caf\u00e9-\U0001F600//"
#line 70 MAPPED
__FILE__
#line 80 "caf\U000000E9-😀//"
__FILE__
#line 90 "literal-\\u00e9-\u0022-\u005c-\u000a.cpp"
__FILE__
INPUT
)
expected=$(cat <<'OUTPUT'
"mapped\\folder\"name.cpp"
""
"café-😀//"
"café-😀//"
"literal-\\u00e9-\"-\\-\n.cpp"
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected __FILE__ after #line:\n%s\n' "$actual" >&2
    exit 1
fi

actual=$("$xcpp" "$@" - <<'INPUT'
#line 50 "\143af\u00e9-\U0001F600//"
__FILE__
INPUT
)
if ! printf '%s\n' "$actual" | grep -F ' 50 "café-😀//"' >/dev/null; then
    printf 'Unexpected escape handling in line marker:\n%s\n' "$actual" >&2
    exit 1
fi
reject_cpp17_input '#line 50 "bad\U00110000.cpp"' "$@" -W0
reject_cpp17_input '#line 50 "bad\uD800.cpp"' "$@" -W0

actual=$("$xcpp" -P -W0 "$@" - <<'INPUT'
#define FILE_NAME "fil\x000000000065-\141\1234.cpp"
#define ID(x) x
#line 100 FILE_NAME
ID(__FILE__)
#line 110 "delimiters-\x22-\134-\012.cpp"
__FILE__
#line 120 "literal-\\x65-\\141.cpp"
__FILE__
#line 130 "nul\x00-ignored.cpp"
__FILE__
#line 140 "utf8-\xC3\251-\351.cpp"
ID(__FILE__)
INPUT
)
expected=$(cat <<'OUTPUT'
"file-aS4.cpp"
"delimiters-\"-\\-\n.cpp"
"literal-\\x65-\\141.cpp"
"nul"
OUTPUT
printf '"utf8-\303\251-\351.cpp"\n')
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected numeric escape handling in #line filenames:\n%s\n' "$actual" >&2
    exit 1
fi
reject_cpp17_input '#line 50 "bad\x.cpp"' "$@" -W0
reject_cpp17_input '#line 50 "bad\x100.cpp"' "$@" -W0
reject_cpp17_input '#line 50 "bad\400.cpp"' "$@" -W0

actual=$("$xcpp" -P -W0 "$@" - <<'INPUT'
#define SIMPLE_NAME "simple-\a\b\f\t\v-\n\r-\'\?\"\\.cpp"
#define ID(x) x
#line 150 SIMPLE_NAME
ID(__FILE__)
#line 160 "simple-\007\x08\014\x09\013-\012\015-\047\077\042\134.cpp"
ID(__FILE__)
INPUT
)
expected=$(printf '"simple-\007\010\014\011\013-\\n\\r-\047?\\"\\\\.cpp"')
if [ "$actual" != "$(printf '%s\n%s' "$expected" "$expected")" ]; then
    printf 'Unexpected simple escape handling in #line filenames:\n%s\n' "$actual" >&2
    exit 1
fi

case "$(uname -s)" in
    Linux|Darwin|FreeBSD)
        scratch=$(mktemp -d)
        trap 'rm -rf "$scratch"' EXIT
        file=$scratch/'one"two\three.cpp'
        printf '__FILE__\n' > "$file"
        spelling=$(printf '%s' "$file" | sed 's/[\\"]/\\&/g')
        actual=$("$xcpp" "$@" "$file")
        if ! printf '%s\n' "$actual" | grep -Fqx "\"$spelling\"" ||
                ! printf '%s\n' "$actual" | grep -F " 1 \"$spelling\"" >/dev/null; then
            printf 'File macro or line marker escaped a path incorrectly:\n%s\n' "$actual" >&2
            exit 1
        fi
        ;;
esac

check_hosted()
{
    expected=$1
    shift
    "$xcpp" -P "$@" "-DEXPECT_HOSTED=$expected" - >/dev/null <<'INPUT'
#if !defined(__STDC_HOSTED__) || __STDC_HOSTED__ != EXPECT_HOSTED
#error incorrect __STDC_HOSTED__ value
#endif
INPUT
}

check_hosted "${XCPP_EXPECT_HOSTED:-1}" "$@"
check_hosted 0 "$@" -ffreestanding
check_hosted 1 "$@" -ffreestanding -fhosted
check_hosted 0 "$@" -fhosted -ffreestanding
check_hosted 0 "$@" -fhosted -h0
check_hosted 1 "$@" -h0 -fhosted

actual=$("$xcpp" -P "$@" - <<'INPUT'
__DATE__
__TIME__
INPUT
)
if ! printf '%s\n' "$actual" | grep -Eq '^"[A-Z][a-z]{2} [ 0-9][0-9] [0-9]{4}"$' ||
        ! printf '%s\n' "$actual" | grep -Eq '^"[0-9]{2}:[0-9]{2}:[0-9]{2}"$'; then
    printf 'Unexpected predefined date or time:\n%s\n' "$actual" >&2
    exit 1
fi

if [ "${XCPP_EXPECT_NEW_ALIGNMENT+x}" = x ]; then
    actual=$(printf '__STDCPP_DEFAULT_NEW_ALIGNMENT__\n' | "$xcpp" -P "$@" -)
    expected=${XCPP_EXPECT_NEW_ALIGNMENT:-__STDCPP_DEFAULT_NEW_ALIGNMENT__}
    if [ "$(printf '%s' "$actual" | tr -d '[:space:]')" != "$expected" ]; then
        printf 'Expected target new alignment %s, got %s.\n' "$expected" "$actual" >&2
        exit 1
    fi
fi

check_capability_macro()
{
    macro=$1
    expected=${2:-$macro}
    shift 2
    actual=$(printf '%s\n' "$macro" | "$xcpp" -P "$@" -)
    if [ "$(printf '%s' "$actual" | tr -d '[:space:]')" != "$expected" ]; then
        printf '%s: expected %s from target probe, got %s.\n' \
            "$macro" "$expected" "$actual" >&2
        exit 1
    fi
}

if [ "${XCPP_EXPECT_THREADS+x}" = x ]; then
    check_capability_macro __STDCPP_THREADS__ "$XCPP_EXPECT_THREADS" "$@"
fi
if [ "${XCPP_EXPECT_STRICT_POINTER_SAFETY+x}" = x ]; then
    check_capability_macro __STDCPP_STRICT_POINTER_SAFETY__ \
        "$XCPP_EXPECT_STRICT_POINTER_SAFETY" "$@"
fi

(
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT

    awk 'BEGIN {
        prefix = "#define AT_LIMIT "
        printf "%s", prefix
        for (i = length(prefix) + 2; i < 65536; i++) {
            if (i == 32768) printf "\\\n"
            printf " "
        }
        print "71"
        print "AT_LIMIT"
    }' > "$scratch/line.cpp"
    actual=$("$xcpp" -P -W0 "$@" "$scratch/line.cpp")
    if [ "$(printf '%s' "$actual" | tr -d '[:space:]')" != 71 ]; then
        printf 'Failed to preprocess a 65536-byte logical line.\n' >&2
        exit 1
    fi

    awk 'BEGIN {
        for (kind = 0; kind < 2; kind++) {
            printf "%s", kind ? "u8R\"abcdefghijklmnop(" : "\""
            for (i = 0; i < 65536; i++) printf "a"
            print kind ? ")abcdefghijklmnop\"" : "\""
        }
    }' > "$scratch/literals.cpp"
    "$xcpp" -P -W0 "$@" "$scratch/literals.cpp" > "$scratch/literals.out"
    if ! cmp -s "$scratch/literals.cpp" "$scratch/literals.out"; then
        printf 'Failed to preserve 65536 bytes in a string literal.\n' >&2
        exit 1
    fi
)
