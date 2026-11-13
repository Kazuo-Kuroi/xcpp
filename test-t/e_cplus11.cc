/*
 *      e_cplus11.cc
 *
 * 2026/11
 *
 * Samples to test Standard C++11 preprocessing.
 * C++11 preprocessor must diagnose all of these samples appropriately.
 * Preprocess with -+ -V201103L options.
 */

/* e_cplus11.1: Too long (more than 16 characters) delimiter of raw string
        literal.    */

    R"abcdefghijklmnopq(x)abcdefghijklmnopq";

/* e_cplus11.2: Invalid character in the delimiter.   */

    R"a b(x)a b";
    R"\(x)\";

/* e_cplus11.3: User-defined literal in #if expression.   */

#if 'a'_x
#endif

/* e_cplus11.4: Multi-character constant with the prefix u or U.  */

#if u'ab'
#endif

/* e_cplus11.5: UCN in an identifier is not in the ranges of Annex E.1,
        or UCN of Annex E.2 begins an identifier.   */

#define a\u00A9     violation of constraint
#define \u0300a     violation of constraint

/* e_cplus11.6: Unterminated raw string literal.    */

    R"(unterminated
