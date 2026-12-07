/* xcpp_out.h: declarations of OUTDEST data types for XCPP  */
#ifndef _XCPP_OUT_H
#define _XCPP_OUT_H

/* Choices for output destination */
typedef enum {
    OUT,                        /* ~= fp_out    */
    ERR,                        /* ~= fp_err    */
    DBG,                        /* ~= fp_debug  */
    NUM_OUTDEST
} OUTDEST;

#endif  /* _XCPP_OUT_H  */
