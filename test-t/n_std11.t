/*
 *      n_std11.t
 *
 * 2026/11
 *
 *   Samples to test Standard C11 preprocessing.
 *   Preprocess with -V201112L option.
 */

/* n_std11.1:   __STDC_VERSION__ is 201112L.    */

/*  201112L;    */
    __STDC_VERSION__;

/* n_std11.2:   String literals with the encoding-prefixes u8, u and U are
        single pp-tokens.   */

#define str( a)     # a

/*  u8"abc" u"abc" U"abc" L"abc";   */
    u8"abc" u"abc" U"abc" L"abc";

/*  "u8\"a\" u\"b\" U\"c\"";    */
    str( u8"a" u"b" U"c");

/* n_std11.3:   Character constants with the prefixes u and U in #if
        expression are evaluated as char16_t and char32_t.    */

#if u'a' == 'a' && U'a' == 'a'
    valid
#endif
#if u'\u5B57' == 0x5B57 && U'\U0001F600' == 0x1F600
    valid
#endif
#if u'\xFFFF' == 0xFFFF && U'\xFFFFFFFF' == 0xFFFFFFFF
    valid
#endif

/* n_std11.4:   u8 is not a prefix of character constant in C11.    */

#define u8  prefix

/*  prefix 'a'; */
    u8'a';

/* n_std11.5:   UCNs in identifiers should be in the ranges of Annex D.1,
        and a UCN in the ranges of Annex D.2 should not begin an identifier.
 */

#define \u00C0bc        1
#define a\u0300         2
#define \U0001F600x     3

/*  1 2 3;  */
    \u00C0bc a\u0300 \U0001F600x;

