#!/bin/sh
# Exercise C++17 macro substitution, stringizing, pasting, and rescanning.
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

actual=$("$xcpp" -P -W0 "$@" - <<'INPUT'
#define STR_(x) #x
#define STR(x) STR_(x)
#define CAT_(a,b) a ## b
#define CAT(a,b) CAT_(a,b)
#define WRAP(x) [x]
#define ID(x) x
#define A value
#define REC(x) REC(x)
#define LEFT RIGHT
#define RIGHT LEFT
#define F(x) X x
#define X F
#define OP(x) x
STR_(A)
STR(A)
STR_(a/**/b)
STR_(a     "q\\z" 'x')
STR_(and %:)
STR(CAT(A,tail))
STR(CAT_(A,tail))
STR(CAT_(,right))
STR(CAT_(left,))
STR(CAT_(,))
STR(REC(1))
STR(LEFT)
STR(WRAP(WRAP(1)))
STR(F(7))
STR(OP(OP)(2))
#define CALL ID
STR(CALL(3))
#define DEFER(a) a
STR(DEFER(CALL)(4))
#define MIX(a, ...) a + __VA_ARGS__
STR((MIX(1, 2, 3)))
#define VA(...) #__VA_ARGS__
VA()
VA(1,(2,3))
#define TRIPLE(a,b,c) a ## b ## c
STR(TRIPLE(a,,b))
STR(TRIPLE(,a,b))
STR(TRIPLE(a,b,))
STR(TRIPLE(,,))
STR(TRIPLE(,a,))
STR(TRIPLE(first ab,,cd last))
#define DIG_JOIN(a,b,c) a %:%: b ## c
STR(DIG_JOIN(he,,llo))
#define DIG_STR(x) %:x
DIG_STR(hello)
#define EQ(a,b) a/**/+ b
#define EQ(a,b) a + /* equivalent whitespace */ b
STR(EQ(1,2))
#define SWITCH() first
STR(SWITCH())
#undef SWITCH
STR(SWITCH())
#define SWITCH() second
STR(SWITCH())
#define SAVED(é) \u00e9
#pragma XCPP push_macro("SAVED")
#undef SAVED
#define SAVED(x) x + 1
STR(SAVED(31))
#pragma XCPP pop_macro("SAVED")
STR(SAVED(31))
#define CROSS(x) x CROSS
STR(CROSS(CROSS)(3))
#define R should_not_expand
#define _tag should_not_expand
STR(1.R"(a")
STR(0x1.R"(a")
STR(.1.R"(a")
STR(1e+R"(a")
STR_(x.R"(a"b)")
STR(R"(a"b)"_tag)
STR(u8"x"_tag)
STR(u8'A'_tag)
STR_(0x1p+2)
STR_(1'e+2)
STR_(<::thing)
STR_(<:::thing)
STR_(<::>)
#define \u00e9 7
#if !defined(\U000000E9) || \U000000E9 != 7
#error Equivalent UCNs must name the same macro
#endif
#undef \U000000E9
#ifdef \u00e9
#error Undefining the alternate spelling must remove the macro
#endif
#define \U000003B1 11
\u03b1
#define x\u0301 9
x\U00000301
#define UCN_PARM(\u00E9) \U000000e9
UCN_PARM(19)
STR_(\u00E9)
STR_(\U000000e9)
STR_("\u00e9")
STR_('\u00e9')
STR_(R"(\u00e9)")
#define \u00e9 7
#if !defined(é) || é != 7
#error raw lookup did not match UCN
#endif
#undef é
#ifdef \u00e9
#error raw undef did not remove UCN
#endif
#define λ 11
\u03bb
#define x́ 9
x\U00000301
#define 𐐀 13
\U00010400
#define RAW_PARM(é, \u03bb) \U000000E9 + λ
RAW_PARM(17, 3)
STR_(é)
STR_(\u00e9)
STR_(u8"x"_é)
STR_(10é)
#define preé 23
CAT_(pre, é)
#define _é 29
WRAP(u8"x"_é)
INPUT
)
expected=$(cat <<'OUTPUT'
"A"
"value"
"a b"
"a \"q\\\\z\" 'x'"
"and %:"
"valuetail"
"Atail"
"right"
"left"
""
"REC(1)"
"LEFT"
"[[1]]"
"F 7"
"OP(2)"
"3"
"4"
"(1 + 2, 3)"
""
"1,(2,3)"
"ab"
"ab"
"ab"
""
"a"
"first abcd last"
"hello"
"hello"
"1 + 2"
"first"
"SWITCH()"
"second"
"31 + 1"
"31"
"CROSS CROSS(3)"
"1.R\"(a\""
"0x1.R\"(a\""
".1.R\"(a\""
"1e+R\"(a\""
"x.R\"(a\"b)\""
"R\"(a\"b)\"_tag"
"u8\"x\"_tag"
"u8'A'_tag"
"0x1p+2"
"1'e+2"
"<::thing"
"<:::thing"
"<::>"
11
9
19
"\u00E9"
"\U000000e9"
"\"\\u00e9\""
"'\\u00e9'"
"R\"(\\u00e9)\""
11
9
13
17 + 3
"é"
"\u00e9"
"u8\"x\"_é"
"10é"
23
[u8"x"_é]
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected C++17 macro expansion:\n%s\n' "$actual" >&2
    exit 1
fi

reject()
{
    input=$1
    shift
    if printf '%s\n' "$input" | "$xcpp" -P "$@" - >/dev/null 2>&1; then
        printf 'Accepted invalid C++17 macro use:\n%s\n' "$input" >&2
        exit 1
    fi
}

reject '#define F(x) #y' "$@"
reject '#define F(\u00e9, \U000000E9) 1' "$@"
reject '#define \u0301x 1' "$@"
reject '#define ́x 1' "$@"
reject '#define F(é, \u00e9) 1' "$@"
reject "$(printf '#define \355\240\200 1')" "$@"
reject "$(printf '#define broken\342')" "$@"
reject '#define F(x) ## x' "$@"
reject '#define F(x) x ##
F(1)' "$@"
reject '#define F(x) x
F(1, 2)' "$@"

# End the input here so there is no later raw delimiter to mask the error.
actual=$(printf '%s\n' '#define S(...) #__VA_ARGS__' 'S(1.R"(a")' |
    "$xcpp" -P "$@" -)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != '"1.R\"(a\""' ]; then
    printf 'A preprocessing number was mistaken for a raw string prefix.\n' >&2
    exit 1
fi

diagnostics=$("$xcpp" -P -W1 "$@" - 2>&1 >/dev/null <<'INPUT'
#define SPELL(x) #x
#define SPELL(x) %:x
#define SPELL(x) %:x
#define JOIN(x,y) x%:%:y
#define JOIN(x,y) x##y
#define JOIN(x,y) x##y
#define SPACE(x,y) x/**/+ y
#define SPACE(x,y) x + /* equivalent whitespace */ y
INPUT
)
count=$(printf '%s\n' "$diagnostics" | awk '/warning: The macro is redefined/ {n++} END {print n+0}')
if [ "$count" -ne 2 ]; then
    printf 'Expected two warnings for macro operator spelling changes:\n%s\n' "$diagnostics" >&2
    exit 1
fi

diagnostics=$("$xcpp" -P -W1 "$@" - 2>&1 >/dev/null <<'INPUT'
#define PICK(\u00e9) \u00e9
#define PICK(\u00e9) \U000000E9
#define PICK(\u00e9) \U000000E9
#define QUOTE(é) #é
#define QUOTE(é) #\u00e9
#define PASTE(é) pre ## é
#define PASTE(é) pre ## \u00e9
#define RESTORED(é) \u00e9
#pragma XCPP push_macro("RESTORED")
#undef RESTORED
#define RESTORED(x) x + 1
#pragma XCPP pop_macro("RESTORED")
#define RESTORED(é) \u00e9
INPUT
)
count=$(printf '%s\n' "$diagnostics" | awk '/warning: The macro is redefined/ {n++} END {print n+0}')
if [ "$count" -ne 3 ]; then
    printf 'Expected three warnings for parameter reference spelling changes:\n%s\n' "$diagnostics" >&2
    exit 1
fi

"$xcpp" -P "$@" - >/dev/null <<'INPUT'
#define \u00e9 7
#pragma XCPP push_macro("é")
#undef é
#define é 9
#pragma XCPP push_macro("\U000000E9")
#undef é
#define \U000000E9 11
#pragma XCPP pop_macro("\u00e9")
#if é != 9
#error first Unicode macro restore failed
#endif
#pragma XCPP pop_macro("\U000000E9")
#if é != 7
#error second Unicode macro restore failed
#endif

/* These names share a bucket with the default 1024-slot macro table. */
#define A 17
#define Aeeeeeeeeei 23
#pragma XCPP push_macro("A")
#if Aeeeeeeeeei != 23
#error saving a macro hid another macro in its bucket
#endif
#undef A
#pragma XCPP pop_macro("A")
#if A != 17 || Aeeeeeeeeei != 23
#error restoring a macro changed either definition
#endif
INPUT

actual=$("$xcpp" -P "$@" - <<'INPUT'
#define VALUE(x) x + 1
#pragma push_macro("VALUE")
#undef VALUE
_Pragma("push_macro(\"VALUE\")")
#pragma push_macro("VALUE")
#define VALUE 9
#pragma pop_macro("VALUE")
#ifdef VALUE
#error first pop must restore the undefined state
#endif
#pragma pop_macro("VALUE")
#ifdef VALUE
#error second pop must restore the undefined state
#endif
#define VALUE 17
#define RESTORE _Pragma("pop_macro(\"VALUE\")")
#define ID(x) x
ID(RESTORE VALUE)
VALUE(4)
#pragma pop_macro("UNMATCHED")
INPUT
)
if [ "$(printf '%s\n' "$actual" | awk 'NF {$1=$1; print}')" != "$(printf '17\n4 + 1')" ]; then
    printf 'Unexpected native macro-stack output:\n%s\n' "$actual" >&2
    exit 1
fi

if "$xcpp" -P -W0 "$@" - >/dev/null 2>&1 <<'INPUT'
#pragma push_macro("VALUE" "EXTRA")
INPUT
then
    printf 'Accepted malformed push_macro.\n' >&2
    exit 1
fi

actual=$(awk 'BEGIN {
    for (i = 1; i <= 255; i++) {
        parameters = parameters (i == 1 ? "" : ",") "p" i
        arguments = arguments (i == 1 ? "" : ",") (i == 255 ? "near" : "0")
    }
    print "#define F(" parameters ",p256) p255 p256 #p256 p256 ## Z Z ## p256 L ## #p256"
    print "F(" arguments ",last)"
    print "#define V(" parameters ",...) __VA_ARGS__"
    print "V(" arguments ",last)"
}' | "$xcpp" -P -W0 "$@" -)
expected=$(printf 'near last "last" lastZ Zlast L"last"\nlast')
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected expansion of the 256th macro argument:\n%s\n' "$actual" >&2
    exit 1
fi

actual=$(
    awk -v raw="$(printf '\360\220\220\200')" 'BEGIN {
        for (i = 1; i <= 1023; i++) {
            encoded = encoded raw
            escaped = escaped "\\U00010400"
        }
        print "#define " escaped "X 43"
        print "#define " encoded "Y 47"
        print "#define F(" escaped "Z) " encoded "Z"
        print encoded "X " escaped "Y F(59)"
    }' | "$xcpp" -P "$@" -e utf8 -
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d; s/[[:blank:]][[:blank:]]*/ /g; s/^ //')" != '43 47 59' ]; then
    printf 'Long UTF-8 and UCN identifiers did not remain distinct.\n' >&2
    exit 1
fi
