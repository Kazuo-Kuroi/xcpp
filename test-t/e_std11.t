/*
 *      e_std11.t
 *
 * 2026/11
 *
 * Samples to test Standard C11 preprocessing.
 * C11 preprocessor must diagnose all of these samples appropriately.
 * Preprocess with -V201112L option.
 */

/* e_std11.1:   UCN in an identifier is not in the ranges of Annex D.1. */

#define a\u00A9     violation of constraint

/* e_std11.2:   UCN of Annex D.2 should not begin an identifier.    */

#define \u0300a     violation of constraint

/* e_std11.3:   A character constant of char16_t cannot represent the
        character.   */

#if u'\U00010000'
#endif

