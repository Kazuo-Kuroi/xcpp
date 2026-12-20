#!/bin/sh
# Exercise C++17 header probes and their effect on the include state.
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

scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir "$scratch/source" "$scratch/include" "$scratch/include/directory.h"
printf '#error probe must not preprocess this file\n' > "$scratch/include/probe.h"
printf '#error probe must not preprocess this file\n' > "$scratch/include/NAME.h"
printf '#pragma once\n#define LOCAL_ENTERED 1\n' > "$scratch/source/local.h"
cat > "$scratch/source/main.cpp" <<'INPUT'
#ifndef __has_include
#error __has_include must be recognized by ifndef
#endif
#if !defined(__has_include) || !defined __has_include
#error __has_include must be recognized by defined
#endif
#ifdef __has_include
operator_available
#endif

#define HEADER "local.h"
#define ANGLE <probe.h>
#define AS_HEADER(path) <path>
#define PATH probe.h
#define WRAP(x) __has_include(x)
#define NAME wrong
#define EMPTY
#define ERASE(x)
#define LPAR (
#define RPAR )

#if !__has_include("local.h") || !__has_include(HEADER) || __has_include(<local.h>)
#error quoted search must use the source directory
#endif
#if !__has_include(<probe.h>) || !__has_include(ANGLE) || !__has_include(AS_HEADER(PATH))
#error angle search must find the include directory
#endif
#if !__has_include(<NAME.h>)
#error a directly spelled header name must remain literal
#endif
#if !__has_include(HEADER EMPTY) || !__has_include(ANGLE ERASE(tokens))
#error empty macro expansions must be allowed after the filename
#endif
#if !__has_include(<NAME.h> EMPTY) || !__has_include("local.h" EMPTY)
#error directly spelled header names must stay literal
#endif
#if !__has_include LPAR HEADER RPAR || !__has_include EMPTY (ANGLE EMPTY)
#error macro expansion must provide the preprocessing parentheses
#endif
#if !WRAP(HEADER) || WRAP("missing-header.h") || __has_include(<directory.h>)
#error unexpected header availability
#endif
#if __has_include("missing-header.h")
#error missing header found
#elif __has_include(HEADER)
elif_probe
#endif
#ifdef LOCAL_ENTERED
#error probing changed the macro table
#endif
#include "local.h"
#ifndef LOCAL_ENTERED
#error probing prevented inclusion of the header
#endif
INPUT

actual=$("$xcpp" -P "$@" -I "$scratch/include" "$scratch/source/main.cpp")
expected=$(printf 'operator_available\nelif_probe')
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected header probe output:\n%s\n' "$actual" >&2
    exit 1
fi

dependencies=$("$xcpp" -M "$@" -I "$scratch/include" "$scratch/source/main.cpp")
case "$dependencies" in
    *probe.h* | *NAME.h*)
        printf 'Probe-only header appeared in the dependency list.\n' >&2
        exit 1 ;;
esac
case "$dependencies" in
    *local.h*) ;;
    *) printf 'Included header is missing from the dependency list.\n' >&2; exit 1 ;;
esac

mkdir "$scratch/include/nested"
printf '#define FROM_SOURCE 1\n' > "$scratch/source/priority.h"
printf '#define FROM_INCLUDE 1\n' > "$scratch/include/priority.h"
printf '#define FROM_PUNCTUATED 1\n' > "$scratch/include/=lookup.h"
printf '#define FROM_NESTED 1\n' > "$scratch/include/nested/priority.h"
cat > "$scratch/include/nested/outer.h" <<'INPUT'
#if !__has_include("priority.h")
#error probe did not search the including header directory
#endif
#include "priority.h"
INPUT
cat > "$scratch/source/lookup.cpp" <<'INPUT'
#define \u00e9 "priority.h"
#define \u03bb <priority.h>
#if !__has_include(é) || !__has_include(\U000000E9)
#error quoted probe failed through a Unicode macro name
#endif
#include é
#undef FROM_SOURCE
#include \U000000E9
#if !defined(FROM_SOURCE) || defined(FROM_INCLUDE)
#error quoted include did not prefer the source directory
#endif
#if !__has_include(λ)
#error angle probe failed through a Unicode macro name
#endif
#include λ
#if !defined(FROM_INCLUDE)
#error angle include did not search the include path
#endif
#undef FROM_INCLUDE
#define ANGLE_END() h>
#if !__has_include(<priority.ANGLE_END())
#error a macro must be able to complete an angle header probe
#endif
#include <priority.ANGLE_END()
#if !defined(FROM_INCLUDE)
#error a macro must be able to complete an angle include
#endif
#if !__has_include(<=lookup.h>)
#error probe failed for a punctuated header name
#endif
#include <=lookup.h>
#if !defined(FROM_PUNCTUATED)
#error direct header name was split into punctuators
#endif
#undef FROM_PUNCTUATED
#define MAKE_ANGLE(path) <path>
#if !__has_include(MAKE_ANGLE(=lookup.h))
#error an expanded opening delimiter must remain a separate token
#endif
#define QUERY(path) __has_include(path)
#define QUERY_ANGLE(path) __has_include(MAKE_ANGLE(path))
#define LOOKUP_PROBE __has_include(MAKE_ANGLE(=lookup.h))
#if !QUERY(MAKE_ANGLE(=lookup.h)) || !QUERY_ANGLE(=lookup.h) || !LOOKUP_PROBE
#error macro-generated probes must preserve the opening delimiter
#endif
#if !(1 || QUERY_ANGLE(=lookup.h)) || (0 && LOOKUP_PROBE)
#error an unevaluated probe changed the condition
#endif
#include MAKE_ANGLE(=lookup.h)
#if !defined(FROM_PUNCTUATED)
#error an expanded opening delimiter merged with the next token
#endif
#if !__has_include(<nested/outer.h>)
#error probe did not find the nested header
#endif
#include <nested/outer.h>
#if !defined(FROM_NESTED)
#error nested quoted include did not prefer the including header directory
#endif
INPUT

"$xcpp" -P "$@" -I "$scratch/include" "$scratch/source/lookup.cpp" >/dev/null

if "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null 2>&1 <<'INPUT'
#define INVALID <=lookup.h>
#include INVALID
INPUT
then
    printf 'Accepted a macro expansion beginning with <= as a header name.\n' >&2
    exit 1
fi

mkdir "$scratch/include/repeated" "$scratch/source/dir."
printf '#define PATH_ENTERED 1\n' > "$scratch/source/path.h"
printf '#define PATH_ENTERED 1\n' > "$scratch/include/path.h"

for operand in '"dir./../path.h"' '<repeated/../path.h>' \
        '<repeated//../path.h>' \
        "<$scratch/include/repeated/../../include/path.h>" \
        "\"$scratch/include/repeated//../path.h\"" \
        "\"$scratch/source/dir./../path.h\""; do
    cat > "$scratch/source/paths.cpp" <<INPUT
#if !__has_include($operand)
#error normalized header probe failed
#endif
#include $operand
#ifndef PATH_ENTERED
#error normalized header was not read
#endif
INPUT
    "$xcpp" -P "$@" -I "$scratch/include" "$scratch/source/paths.cpp" >/dev/null
done

printf '#define DOUBLE_SPACE_HEADER 1\n' > "$scratch/include/two  spaces.h"
cat > "$scratch/source/slashes.cpp" <<'INPUT'
#define PROBE __has_include
#define ALIAS PROBE
#define PROBE_FN() ALIAS
#define IGNORE(arg) 1
#define CYCLE_A CYCLE_B
#define CYCLE_B CYCLE_A
#define PASTE(a,b) a##b
#define PASTED_PROBE __has_ ## include
#define FORWARD_PASTE(a,b) PASTE(a,b)
#define PROBE_STEM __has_
#define STEM() PROBE_STEM
#define QUOTED_STEM(ignored) PROBE_STEM
#define PICK_FIRST(a,b) a
#define PASTED_STEM() PASTE(__,has_)
#define WRAP_PASTE(a,b) FORWARD_PASTE(PICK_FIRST(a,+),b)
#if 0
#elif (1 < 2) && __has_include /* operand */ ( <repeated//../path.h> ) // trailing
%: /* directive */ include /* header */ <repeated//../path.h> /* trailing */
#endif
#ifndef PATH_ENTERED
#error comment handling around the direct angle header changed lookup
#endif
#if __has_include(<missing/*path.h>) || __has_include(<missing"quote.h>)
#error an absent header with literal punctuation was found
#endif
#if !PROBE /* operator */ ( /* operand */ <repeated//../path.h>) \
    || !ALIAS(<repeated//../path.h>) || !PROBE_FN()(<repeated//../path.h>)
#error a probe alias lost a literal pair of slashes
#endif
#if PROBE(<missing/*path.h>) || PROBE_FN()(<missing/*path.h>)
#error an alias found an absent header with literal slash-star
#endif
#if !PASTE(__has_,include)(<repeated//../path.h>) \
    || !PASTED_PROBE(<repeated//../path.h>) \
    || !FORWARD_PASTE(PROBE_STEM,include)(<repeated//../path.h>)
#error a pasted probe lost a literal pair of slashes
#endif
#if PASTE(__has_include,)(<missing/*path.h>)
#error a pasted probe found an absent header with literal slash-star
#endif
#if !FORWARD_PASTE(STEM(),include)(<repeated//../path.h>) \
    || !FORWARD_PASTE(PICK_FIRST(PASTED_STEM(),+),include)(<repeated//../path.h>) \
    || !WRAP_PASTE(STEM(),include)(<repeated//../path.h>)
#error a nested paste operand lost a literal pair of slashes
#endif
#if FORWARD_PASTE(STEM(),include)(<missing/*path.h>)
#error a nested paste operand found an absent header with literal slash-star
#endif
#if !FORWARD_PASTE(QUOTED_STEM(") escaped \" // /* ("),include)(<repeated//../path.h>) \
    || !FORWARD_PASTE(QUOTED_STEM(')'),include)(<repeated//../path.h>) \
    || !FORWARD_PASTE(QUOTED_STEM(R"tag(") // /* , ")tag"),include)(<repeated//../path.h>)
#error quoted tokens changed the extent of a pasted probe call
#endif
#if (1'000 != 1000) || FORWARD_PASTE(QUOTED_STEM("(,)"),include)(<missing/*path.h>)
#error a quoted macro argument changed the header probe result
#endif
#if __has_include(<missing"quote.h>) \
    || !FORWARD_PASTE(QUOTED_STEM("discarded"),include)(<repeated//../path.h>)
#error a preceding header name changed the quote handling in a later probe
#endif
#if !IGNORE(PASTE(PROBE_STEM,include)(<ordinary/* > */))
#error operands next to a paste operator must retain their original spelling
#endif
#if !IGNORE(PASTE(STEM(),include)(<ordinary/* > */))
#error a direct paste must not prescan a function-like operand
#endif
#if !IGNORE(CYCLE_A(<ordinary/* > */))
#error a macro cycle must leave ordinary comments intact
#endif
#if !__has_include(<two  spaces.h>)
#error probe changed the header name spacing
#endif
#include <two  spaces.h>
#ifndef DOUBLE_SPACE_HEADER
#error include changed the header name spacing
#endif
#if (1 < 2) // An ordinary less-than operator leaves a trailing comment.
ordinary_comment
#endif
INPUT
actual=$("$xcpp" -P "$@" -I "$scratch/include" "$scratch/source/slashes.cpp")
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != ordinary_comment ]; then
    printf 'Unexpected output around angle headers and comments:\n%s\n' "$actual" >&2
    exit 1
fi

cat > "$scratch/source/quoted.cpp" <<'INPUT'
#if __has_include("missing\unit.h")
#error an absent quoted header was found
#endif
INPUT
"$xcpp" -P "$@" "$scratch/source/quoted.cpp" >/dev/null

# Backslashes can be ordinary filename characters on these hosts.
case "$(uname -s)" in
    Linux|Darwin|FreeBSD|NetBSD|OpenBSD)
        mkdir "$scratch/include/*"
        touch "$scratch/include/*/probe.h"
        "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null <<'INPUT'
#define \u03c0 __has_include
#define REVERSE_PASTE(a,b) b %:%: a
#define FORWARD_PASTE(a,b) REVERSE_PASTE(b,a)
#define STEM() __has_
#define ENDING() include
#define PICK_FIRST(a,b) a
#if !π(<./*/probe.h>) || !\u03c0(<./*/probe.h>)
#error an aliased probe must find a path containing literal slash-star
#endif
#if !REVERSE_PASTE(include,__has_)(<./*/probe.h>)
#error a pasted probe must find a path containing literal slash-star
#endif
#if !FORWARD_PASTE(STEM(),ENDING())(<./*/probe.h>)
#error forwarded function-like operands must preserve literal slash-star
#endif
#if !FORWARD_PASTE(PICK_FIRST(__has_,u8"(,)"),ENDING())(<./*/probe.h>)
#error a discarded quoted argument changed the slash-star header path
#endif
INPUT

        printf '#define LITERAL_PATH 1\n' > "$scratch/source/literal\unit.h"
        printf '#define PARTIAL_UCN_PATH 1\n' > "$scratch/source/literal\u12tail.h"
        cat > "$scratch/source/literal.cpp" <<'INPUT'
#if 0
#elif __has_include /* header probe */ ("literal\unit.h")
%: /* directive */ include "literal\unit.h" // trailing comment
#endif
#ifndef LITERAL_PATH
#error literal backslash path was not included
#endif
#undef LITERAL_PATH
#define LITERAL_HEADER "literal\unit.h"
#define PARTIAL_UCN_HEADER "literal\u12tail.h"
#if !__has_include(LITERAL_HEADER) || !__has_include(PARTIAL_UCN_HEADER)
#error macro header probes must preserve literal backslashes and following text
#endif
#include LITERAL_HEADER
#include PARTIAL_UCN_HEADER
#if !defined(LITERAL_PATH) || !defined(PARTIAL_UCN_PATH)
#error macro-expanded quoted header did not preserve its filename spelling
#endif
INPUT
        "$xcpp" -P "$@" "$scratch/source/literal.cpp" >/dev/null

        printf '#define NUMERIC_PATH 1\n' > "$scratch/source/123\u12tail.h"
        printf '#define UPPERCASE_PATH 1\n' > "$scratch/source/literal\Unit.h"
        printf '#define DOUBLE_BACKSLASH_PATH 1\n' > "$scratch/source/literal\\\\unit.h"
        printf '#define FULL_UCN_PATH 1\n' > "$scratch/source/\u00E9.h"
        cat > "$scratch/source/angle.cpp" <<'INPUT'
#define LITERAL_HEADER <literal\unit.h>
#define AS_ANGLE(path) <path>
#define PARTIAL_UCN_HEADER AS_ANGLE(literal\u12tail.h)
#define NUMERIC_HEADER <123\u12tail.h>
#define UPPERCASE_HEADER <literal\Unit.h>
#define DOUBLE_BACKSLASH_HEADER <literal\\unit.h>
#define FULL_UCN_HEADER <\u00E9.h>
#if !__has_include(LITERAL_HEADER) || !__has_include(PARTIAL_UCN_HEADER) \
    || !__has_include(NUMERIC_HEADER) || !__has_include(UPPERCASE_HEADER) \
    || !__has_include(DOUBLE_BACKSLASH_HEADER) || !__has_include(FULL_UCN_HEADER)
#error macro angle header probes must preserve literal backslash spelling
#endif
#include LITERAL_HEADER
#include PARTIAL_UCN_HEADER
#include NUMERIC_HEADER
#include UPPERCASE_HEADER
#include DOUBLE_BACKSLASH_HEADER
#include FULL_UCN_HEADER
#if !defined(LITERAL_PATH) || !defined(PARTIAL_UCN_PATH) || !defined(NUMERIC_PATH) \
    || !defined(UPPERCASE_PATH) || !defined(DOUBLE_BACKSLASH_PATH) \
    || !defined(FULL_UCN_PATH)
#error macro-expanded angle header did not preserve its filename spelling
#endif
INPUT
        "$xcpp" -P "$@" -I "$scratch/source" "$scratch/source/angle.cpp" >/dev/null

        printf '#define STRING_TOKEN_PATH 1\n' > "$scratch/include/\"a>b\".h"
        printf '#define CHAR_TOKEN_PATH 1\n' > "$scratch/include/'>'.h"
        cat > "$scratch/source/angle-tokens.cpp" <<'INPUT'
#define STRING_TOKEN "a>b"
#define STRING_HEADER <STRING_TOKEN.h>
#define AS_ANGLE(path) <path>
#define CHAR_HEADER AS_ANGLE('>'.h)
#define EMPTY
#define QUERY(path) __has_include(path)
#if !__has_include(STRING_HEADER) || !__has_include(CHAR_HEADER)
#error header probe treated a quoted character as an angle delimiter
#endif
#if !QUERY(AS_ANGLE(STRING_TOKEN.h)) || !QUERY(CHAR_HEADER)
#error macro-generated probes must keep quoted tokens intact without adding spaces
#endif
#include STRING_HEADER EMPTY
#include CHAR_HEADER
#if !defined(STRING_TOKEN_PATH) || !defined(CHAR_TOKEN_PATH)
#error angle include treated a quoted character as a closing delimiter
#endif
INPUT
        "$xcpp" -P "$@" -I "$scratch/include" "$scratch/source/angle-tokens.cpp" >/dev/null
        ;;
esac

check_header_encoding()
{
    encoding=$1
    source_name=$2
    shift 2

    utf8_name=$(printf '\350\241\250')
    utf8_probe=$(printf '\350\241\250.probe')
    dir="$scratch/$encoding"
    mkdir -p "$dir/$utf8_name"
    printf '#include "child.h"\n' > "$dir/$utf8_name/header.h"
    printf '#define MAPPED_HEADER 1\n' > "$dir/$utf8_name/child.h"
    printf '#error probe-only header was entered\n' > "$dir/$utf8_probe"

    cat > "$dir/input.cpp" <<INPUT
#define HEADER <$source_name/header.h>
#if !__has_include(HEADER) || !__has_include("$source_name.probe")
#error mapped header probe failed
#endif
#include HEADER
#if !defined(MAPPED_HEADER)
#error mapped header or relative child was not included
#endif
INPUT

    # Cygwin's runtime owns the mapping of non-UTF-8 filesystem bytes.
    # Exercise original-byte filenames on hosts that expose them directly.
    case "$(uname -s)" in
        Linux|FreeBSD|NetBSD|OpenBSD)
            mkdir "$dir/$source_name"
            printf '#error mapped filename should take precedence\n' > "$dir/$source_name/header.h"
            printf '#define BYTE_HEADER 1\n' > "$dir/$source_name/fallback.h"
            cat >> "$dir/input.cpp" <<INPUT
#if !__has_include("$source_name/fallback.h")
#error original-byte header probe failed
#endif
#include "$source_name/fallback.h"
#ifndef BYTE_HEADER
#error original-byte header was not included
#endif
INPUT
            ;;
    esac

    "$xcpp" -P "$@" -e "$encoding" -I "$dir" "$dir/input.cpp" >/dev/null
    dependencies=$("$xcpp" -M "$@" -e "$encoding" -I "$dir" "$dir/input.cpp")
    case "$dependencies" in
        *"$utf8_probe"*)
            printf 'Mapped probe-only header appeared in the dependency list.\n' >&2
            exit 1 ;;
    esac
    case "$dependencies" in
        *"$utf8_name/header.h"*"$utf8_name/child.h"*) ;;
        *) printf 'Mapped headers are missing from the dependency list.\n' >&2; exit 1 ;;
    esac
}

if [ "${XCPP_EXPECT_LEGACY_UCN:-}" = 1 ]; then
    case "$(uname -s)" in
        Linux|FreeBSD|NetBSD|OpenBSD|CYGWIN*)
            check_header_encoding euc_jp "$(printf '\311\275')" "$@"
            check_header_encoding sjis "$(printf '\225\\')" "$@"
            check_header_encoding gb2312 "$(printf '\261\355')" "$@"
            ;;
    esac
fi

check_windows_unicode_headers()
{
    parent=$(printf '\350\241\250')
    child=$(printf '\360\237\214\237')
    mkdir "$scratch/include/$parent"
    printf '#define WINDOWS_WIDE_INCLUDED 1\n' > "$scratch/include/$parent/$child.h"
    cat > "$scratch/include/$parent/header.h" <<INPUT
#pragma once
#if !__has_include("$child.h")
#error Unicode child header probe failed
#endif
#include "$child.h"
windows_wide_header
INPUT

    actual=$(cat <<INPUT | "$xcpp" -P "$@" -e utf8 -I "$scratch/include" -
#if !__has_include(<$parent/header.h>)
#error Unicode header probe failed
#endif
#include <$parent/header.h>
#include <$parent/header.h>
#ifndef WINDOWS_WIDE_INCLUDED
#error Unicode child header was not read
#endif
INPUT
)
    if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != windows_wide_header ]; then
        printf 'Unexpected Unicode Windows header output:\n%s\n' "$actual" >&2
        exit 1
    fi
}

check_windows_unicode_arguments()
{
    unicode=$(printf '\360\237\214\237')
    input="$scratch/$unicode source.cpp"
    output="$scratch/$unicode output.i"
    includes="$scratch/$unicode includes"
    mkdir "$includes"
    printf '#define ARG_PATH_VALUE 71\n' > "$includes/arg-path.h"
    cat > "$input" <<'INPUT'
#if !__has_include(<arg-path.h>)
#error Unicode include directory was not found
#endif
#include <arg-path.h>
ARG_PATH_VALUE
INPUT

    "$xcpp" -P "$@" -e utf8 -I "$includes" "$input" "$output"
    if [ "$(sed '/^[[:space:]]*$/d' "$output")" != 71 ]; then
        printf 'Unexpected output from Unicode command-line paths.\n' >&2
        exit 1
    fi
    dependencies=$("$xcpp" -M "$@" -e utf8 -I "$includes" "$input")
    case "$dependencies" in
        *"$unicode includes"*/arg-path.h* | *"$unicode\ includes"*/arg-path.h*) ;;
        *) printf 'Unicode include path is missing from dependencies.\n' >&2; exit 1 ;;
    esac
}

case "$(uname -s)" in
    MINGW*|MSYS*)
        check_windows_unicode_headers "$@"
        if [ "${XCPP_TEST_WINDOWS_ARGV:-1}" != 0 ]; then
            check_windows_unicode_arguments "$@"
        fi
        ;;
esac

mkdir "$scratch/depth"
depth=256
printf 'maximum_include_depth\n' > "$scratch/depth/$depth.h"
while [ "$depth" -gt 0 ]; do
    next=$depth
    depth=$((depth - 1))
    printf '#include "%s.h"\n' "$next" > "$scratch/depth/$depth.h"
done
actual=$("$xcpp" -P "$@" "$scratch/depth/0.h")
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != maximum_include_depth ]; then
    printf 'Failed to read a header 256 levels below the source file.\n' >&2
    exit 1
fi

for operand in '()' '("")' '(123)' '(<probe.h)' '("probe.h" extra)' '(<probe.h>' ''; do
    if printf '#if __has_include%s\n#endif\n' "$operand" |
            "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null 2>&1; then
        printf 'Accepted invalid __has_include operand %s.\n' "$operand" >&2
        exit 1
    fi
done

if "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null 2>&1 <<'INPUT'
#define ANGLE <probe.h>
#define EXTRA stray
#if 0 && __has_include(ANGLE EXTRA)
#endif
INPUT
then
    printf 'Accepted extra tokens after a header operand.\n' >&2
    exit 1
fi

for input in '#define __has_include 0' '#undef __has_include' '__has_include(<probe.h>)'; do
    if printf '%s\n' "$input" | "$xcpp" -P "$@" - >/dev/null 2>&1; then
        printf 'Accepted invalid use of __has_include: %s\n' "$input" >&2
        exit 1
    fi
done

if "$xcpp" -P "$@" - >/dev/null 2>&1 <<'INPUT'
#define PROBE __has_include
PROBE("missing.h")
INPUT
then
    printf 'Accepted macro-expanded __has_include outside a conditional directive.\n' >&2
    exit 1
fi

for expression in 'CALL(__has_include)' 'CALL(ALIAS)' 'CALL(ID(ALIAS))' \
        'CALL(PASTE(__has_,include))' 'ID(__has_include)(<probe.h>)' \
        '1 || CALL(__has_include)'; do
    if "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null 2>&1 <<INPUT
#define CALL(op) op(<probe.h>)
#define ALIAS __has_include
#define ID(x) x
#define PASTE(a,b) a##b
#if $expression
#endif
INPUT
    then
        printf 'Accepted a bare __has_include macro argument in %s.\n' "$expression" >&2
        exit 1
    fi
done

actual=$("$xcpp" -P "$@" -I "$scratch/include" - <<'INPUT'
#define ID(x) x
#define ALIAS __has_include
#define DISCARD(x) 1
#define STR(x) #x
#define JOIN(x) x##suffix
#define __has_includesuffix 1
#if !ID(__has_include(<probe.h>)) || !ID(ALIAS(<probe.h>))
#error complete probes must survive argument expansion
#endif
#if !DISCARD(__has_include) || !JOIN(__has_include)
#error discarded or pasted arguments must not be expanded
#endif
STR(__has_include)
INPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != '"__has_include"' ]; then
    printf 'Unexpected stringizing of __has_include.\n' >&2
    exit 1
fi

mkdir "$scratch/include/nested-probe"
printf '#define LITERAL_PROBE_HEADER 1\n' > \
    "$scratch/include/nested-probe/__has_include(foo).h"
"$xcpp" -P "$@" -I "$scratch/include" - >/dev/null <<'INPUT'
#define QUOTED "nested-probe/__has_include(foo).h"
#if !__has_include(<nested-probe/__has_include(foo).h>) || !__has_include(QUOTED)
#error the operator spelling is allowed inside a header-name token
#endif
#include <nested-probe/__has_include(foo).h>
#ifndef LITERAL_PROBE_HEADER
#error expected direct inclusion of the literal header
#endif
#undef LITERAL_PROBE_HEADER
#include QUOTED
#ifndef LITERAL_PROBE_HEADER
#error expected inclusion of the macro-expanded quoted header
#endif
INPUT

for expression in 'ID(__has_include(<nested-probe/__has_include(foo).h>))' \
        '__has_include(NESTED)' '__has_include(ALIASED)' \
        '0 && __has_include(NESTED)'; do
    if "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null 2>&1 <<INPUT
#define ID(x) x
#define PROBE __has_include
#define NESTED <nested-probe/__has_include(foo).h>
#define ALIASED <nested-probe/PROBE(foo).h>
#if $expression
#endif
INPUT
    then
        printf 'Accepted a nested __has_include token in %s.\n' "$expression" >&2
        exit 1
    fi
done

if "$xcpp" -P "$@" -I "$scratch/include" - >/dev/null 2>&1 <<'INPUT'
#define HEADER <nested-probe/__has_include(foo).h>
#include HEADER
INPUT
then
    printf 'Accepted __has_include as an identifier in an expanded #include.\n' >&2
    exit 1
fi

actual=$("$xcpp" -P -W0 "$@" -I "$scratch/include" - <<'INPUT'
#define NOTE(text) _Pragma(#text)
#define HEADER "probe.h"
#if __has_include(NOTE(message("before header")) HEADER)
before_header
#endif
#if __has_include(<probe.h> NOTE(message("after header")))
after_header
#endif
INPUT
)
expected=$(cat <<'OUTPUT'
#pragma message("before header")
before_header
#pragma message("after header")
after_header
OUTPUT
)
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected pragma expansion in header probe operands:\n%s\n' "$actual" >&2
    exit 1
fi

printf '#define INCLUDED_LITERAL_NAME 1\n' > "$scratch/include/LITERAL_NAME.h"
"$xcpp" -P -W0 "$@" -I "$scratch/include" - >/dev/null <<'INPUT'
#define EMPTY
#define DISCARD(x)
#define LITERAL_NAME other_name
#include "LITERAL_NAME.h" EMPTY
#ifndef INCLUDED_LITERAL_NAME
#error expected a literal quoted include followed by an empty macro
#endif
#undef INCLUDED_LITERAL_NAME
#include <LITERAL_NAME.h> DISCARD(trailing_tokens)
#ifndef INCLUDED_LITERAL_NAME
#error expected a literal angle include followed by an empty macro
#endif
INPUT

if "$xcpp" -P -W0 "$@" -I "$scratch/include" - >/dev/null 2>&1 <<'INPUT'
#define EXTRA unexpected
#include <LITERAL_NAME.h> EXTRA
INPUT
then
    printf 'Accepted nonempty trailing tokens after a literal include.\n' >&2
    exit 1
fi

printf 'first_header\n' > "$scratch/include/with-pragma.h"
actual=$("$xcpp" -P -W0 "$@" -I "$scratch/include" - <<'INPUT'
#define NOTE _Pragma("message(\"include operand\")")
#define HEADER "with-pragma.h"
#define COMPLETE NOTE HEADER
#include COMPLETE
#include <with-pragma.h> NOTE
#pragma push_macro("HEADER")
#undef HEADER
#define HEADER "missing-after-pragma.h"
#define RESTORE _Pragma("pop_macro(\"HEADER\")")
#include RESTORE HEADER
INPUT
)
expected=$(printf '#pragma message("include operand")\nfirst_header\n#pragma message("include operand")\nfirst_header\nfirst_header')
if [ "$(printf '%s\n' "$actual" | sed '/^[[:space:]]*$/d')" != "$expected" ]; then
    printf 'Unexpected pragma expansion in #include operands:\n%s\n' "$actual" >&2
    exit 1
fi

for operand in 'R"(with-pragma.h)"' 'u8"with-pragma.h"' '"with-pragma.h"_suffix'; do
    if diagnostics=$("$xcpp" -P -W0 "$@" -I "$scratch/include" - 2>&1 >/dev/null <<INPUT
#define HEADER $operand
#include HEADER
INPUT
        ) || ! printf '%s\n' "$diagnostics" | grep -Fq 'Not a header name'; then
        printf 'Expected a header-name diagnostic for %s.\n%s\n' "$operand" "$diagnostics" >&2
        exit 1
    fi
done

for form in '#include ""' '#include <>' '#include QUOTED' '#include ANGLE'; do
    if diagnostics=$("$xcpp" -P -W0 "$@" -I "$scratch/include" - 2>&1 >/dev/null <<INPUT
#define QUOTED ""
#define ANGLE <>
$form
INPUT
        ) || ! printf '%s\n' "$diagnostics" | grep -Fq 'Empty header name in #include'; then
        printf 'Expected an empty-header diagnostic for %s.\n%s\n' "$form" "$diagnostics" >&2
        exit 1
    fi
done
