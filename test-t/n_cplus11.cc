/*
 *      n_cplus11.cc
 *
 * 2026/11
 *
 *   Samples to test Standard C++11 preprocessing.
 *   Preprocess with -+ -V201103L options (and -3 -2 options to test
 * trigraphs and digraphs).
 */

/* n_cplus11.1: __cplusplus is 201103L.   */

/*  201103L;    */
    __cplusplus;

/* n_cplus11.2: Raw string literals.    */

/*  Neither escape sequence nor '"' terminates the literal. */
/*  R"(a\n"b")";    */
    R"(a\n"b")";

/*  Delimiter.  */
/*  R"delim(x)" )delim";    */
    R"delim(x)" )delim";

/*  The literal may span the lines.  The <newline>s are preserved.  */
/*  R"(line 1
line 2)";   */
    R"(line 1
line 2)";

/*  Trigraph and <backslash><newline> in the literal are not converted,
    even if -3 option is specified.  */
/*  R"(??= \
)"; */
    R"(??= \
)";

/*  Encoding prefixes.  */
/*  LR"(w)" uR"(u)" UR"(U)" u8R"(u8)";  */
    LR"(w)" uR"(u)" UR"(U)" u8R"(u8)";

/*  Stringizing a raw string literal escapes '\\' and '"'.  */
#define str( a)     # a
/*  "R\"(a\\n\"b\")\"";   */
    str( R"(a\n"b")");

/*  A macro definition may contain a raw string literal spanning lines.    */
#define RS  R"(in
macro)"
/*  R"(in
macro)";    */
    RS;

/* n_cplus11.3: User-defined literals are single pp-tokens: the suffix is
        not macro-expanded, and ## can generate them.  */

#define _x  not expanded

/*  "abc"_x 'c'_x 12_x 1.5_x;   */
    "abc"_x 'c'_x 12_x 1.5_x;

#define cat( a, b)  a ## b
/*  "abc"_x;    */
    cat( "abc", _x);

/* n_cplus11.4: <:: is < followed by :: unless the next character is : or >.
        (Test with -2 option.)  */

/*  std::vector<::std::string> v;   */
    std::vector<::std::string> v;

/* n_cplus11.5: Variadic macro is a standard feature of C++11.
        No warning should be issued even with -W2 option.   */

#define debug( ...) fprintf( stderr, __VA_ARGS__)

/*  fprintf( stderr, "%d", 1);  */
    debug( "%d", 1);

/* n_cplus11.6: Range of line number in #line directive is
        [1..2147483647].   */

/*  2147483647; */
#line   2147483647
    __LINE__;
#line   100 /* Resume the real line number  */

/* n_cplus11.7: Character constants with the prefixes u and U in #if
        expression are evaluated as char16_t and char32_t.    */

#if u'\u5B57' == 0x5B57 && U'\U0001F600' == 0x1F600
    valid
#endif

/* n_cplus11.8: The source file need not end in a <newline>.
        No warning should be issued.    */
    end;