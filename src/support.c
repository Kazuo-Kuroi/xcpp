/*-
 * Copyright (c) 1998, 2002-2008 Kiyoshi Matsui <kmatsui@t3.rim.or.jp>
 * All rights reserved.
 *
 * Some parts of this code are derived from the public domain software
 * DECUS cpp (1984,1985) written by Martin Minow.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

/*
 *                          S U P P O R T . C
 *                  S u p p o r t   R o u t i n e s
 *
 * The common routines used by several source files are placed here.
 */

/*
 * The following are global functions.
 *
 * get_unexpandable()   Gets the next unexpandable token in the line, expanding
 *              macros.
 *              Called from #if, #line and #include processing routines.
 * skip_nl()    Skips over a line.
 * skip_ws()    Skips over white spaces but not skip over the end of the line.
 *              skip_ws() skips also COM_SEP and TOK_SEP.
 * scan_token() Reads the next token of any type into the specified output
 *              pointer, advances the pointer, returns the type of token.
 * scan_quote() Reads a string literal, character constant or header-name from
 *              the input stream, writes out to the specified buffer and
 *              returns the advanced output pointer.
 * get_ch()     Reads the next byte from the current input stream, handling
 *              end of (macro/file) input and embedded comments appropriately.
 * cnv_trigraph()   Maps trigraph sequence to C character.
 * cnv_digraph()    Maps digraph sequence to C character.
 * id_operator()    See whether the identifier is an operator in C++.
 * unget_ch()   Pushs last gotten character back on the input stream.
 * unget_string()   Pushs sequence on the input stream.
 * save_string() Saves a string in malloc() memory.
 * get_file()   Initializes a new FILEINFO structure, called when #include
 *              opens a new file, or from unget_string().
 * xmalloc()    Gets a specified number of bytes from heap memory.
 *              If malloc() returns NULL, exits with a message.
 * xrealloc()   realloc().  If it fails, exits with a message.
 * get_src_location()   Trace back line-column datum into pre-line-splicing
 *              phase.  A function for -K option.
 * cfatal(), cerror(), cwarn()
 *              These routines format print messages to the user.
 * xcpp_fputc(), xcpp_fputs(), xcpp_fprintf()
 *              Wrap library functions to support alternate output to memory
 *              buffer.
 */

#if PREPROCESSED
#include    "xcpp.H"
#else
#include    "system.H"
#include    "internal.H"
#endif

static void     scan_id( int c);
                /* Scan an identifier           */
static char *   scan_number( int c, char * out, char * out_end);
                /* Scan a preprocessing number  */
static char *   scan_number_prestd( int c, char * out, char * out_end);
                /* scan_number() for pre-Standard mode  */
#if OK_UCN
static int      ucn_digits( const char * suffix);
static char *   scan_ucn( int cnt, char * out, int id_pos);
static int      source_id_byte( int c);
static int      scan_source_id_char( int c, int id_pos);
static void     check_id_char( unsigned long value, int id_pos);
                /* Scan an UCN sequence         */
#endif
static int      str_prefix( int c, char ** out_pp, int * raw);
                /* Scan a prefix of a literal   */
static int      is_raw_prefix( const char * start, const char * end,
                        const char * mb_end);
                /* Check a prefix of raw string */
static char *   scan_raw_string( char * out, char * out_end, int diag);
                /* Scan a raw string literal    */
static int      raw_getc( int revert);
                /* Get a char of raw string     */
static char *   scan_op( int c, char * out);
                /* Scan an operator or a punctuator     */
static char *   parse_line( void);
                /* Parse a logical line and convert comments    */
static char *   read_a_comment( char * sp, size_t * sizp);
                /* Read over a comment          */
static char *   get_line( int in_comment);
                /* Get a logical line from file, handle line-splicing   */
static char *   read_lines( char * ptr, int in_comment);
                /* Read physical lines into a logical line  */
static int      phase_1_2( char * ptr, int * cat_line);
                /* Convert trigraphs, check <backslash><newline>    */
static void     record_edit( size_t pos, int kind, int ch);
                /* Record a phase 1, 2 conversion   */
static char *   at_eof( int in_comment);
                /* Check erroneous end of file  */
static void     do_msg( const char * severity, const char * format
        , const char * arg1, long arg2, const char * arg3);
                /* Putout diagnostic message    */
static char *   cat_line( int del_bsl);
                /* Splice the line              */
static void     put_line( char * out, FILE * fp);
                /* Put out a logical line       */
static void     dump_token( int token_type, const char * cp);
                /* Dump a token and its type    */

#define EXP_MAC_IND_MAX     16
/* Information of current expanding macros for diagnostic   */
static struct {
    const char *    name;       /* Name of the macro just expanded  */
    int             to_be_freed;    /* Name should be freed later   */
} expanding_macro[ EXP_MAC_IND_MAX];
static int  exp_mac_ind = 0;        /* Index into expanding_macro[] */

static int  in_token = FALSE;       /* For token scanning functions */
static int  in_string = FALSE;      /* For get_ch() and parse_line()*/
static int  squeezews = FALSE;

#define MAX_CAT_LINE    256
/* Information on line catenated by <backslash><newline>    */
/* and by line-crossing comment.  This is for -K option.    */
typedef struct catenated_line {
    long    start_line;         /* Starting line of catenation      */
    long    last_line;          /* Ending line of catanation        */
    size_t  len[ MAX_CAT_LINE + 1];
                        /* Length of successively catenated lines   */
} CAT_LINE;
static CAT_LINE bsl_cat_line;
        /* Datum on the last catenated line by <backslash><newline> */
static CAT_LINE com_cat_line;
        /* Datum on the last catenated line by a line-crossing comment  */

/*
 * Record of the conversions of translation phase 1 and 2 (trigraph
 * replacement and line splicing) done on the current logical line.  A raw
 * string literal of C++11 reverts these conversions, so scan_raw_string()
 * refers to this record.  'pos' is the offset in infile->buffer.
 */
#define EDIT_SPLICE     0   /* <backslash><newline> was deleted at pos      */
#define EDIT_TRI_SPLICE 1   /* "??/"<newline> was deleted at pos            */
#define EDIT_TRIGRAPH   2   /* The char at pos was converted from "??"ch    */
typedef struct line_edit {
    size_t  pos;                /* Offset in infile->buffer         */
    int     kind;               /* One of EDIT_*                    */
    int     ch;                 /* The third char of the trigraph   */
    long    next_line;          /* Line following a splice          */
} LINE_EDIT;
static LINE_EDIT *  line_edits = NULL;  /* Edits on the current line    */
static int  n_line_edits = 0;           /* Number of the edits          */
static int  max_line_edits = 0;         /* Allocated size of line_edits */
static int  in_raw_string = FALSE;  /* Reading lines of a raw string literal*/
/* Physical line numbers after phase 3, keyed by output buffer offset. */
static FILEINFO *   parsed_file;
static size_t       parsed_length;
static long         parsed_lines[ NBUFF];
static long         logical_start_line;
static int  recording_edits = FALSE;    /* cnv_trigraph() records the edits */

/* Positions of an UCN for scan_ucn()   */
#define UCN_IN_LITERAL  0   /* In a string literal or character constant    */
#define UCN_ID_FIRST    1   /* The first character of an identifier         */
#define UCN_ID_REST     2   /* A subsequent character of an identifier      */

#if XCPP_LIB
static int  use_mem_buffers = FALSE;

void    init_support( void)
{
    in_token = in_string = squeezews = FALSE;
    bsl_cat_line.len[ 0] = com_cat_line.len[ 0] = 0;
    clear_exp_mac();
}

typedef struct  mem_buf {
    char *  buffer;
    char *  entry_pt;
    size_t  size;
    size_t  bytes_avail;
} MEMBUF;

static MEMBUF   mem_buffers[ NUM_OUTDEST];

void    xcpp_use_mem_buffers(
    int    tf
)
{
    int i;

    use_mem_buffers = tf ? TRUE : FALSE;

    for (i = 0; i < NUM_OUTDEST; ++i) {
        if (mem_buffers[ i].buffer)
            /* Free previously allocated memory buffer  */
            free( mem_buffers[ i].buffer);
        if (use_mem_buffers) {
            /* Output to memory buffers instead of files    */
            mem_buffers[ i].buffer = NULL;
            mem_buffers[ i].entry_pt = NULL;
            mem_buffers[ i].size = 0;
            mem_buffers[ i].bytes_avail = 0;
        }
    }
}

int    using_mem_buffers( void)
{
    return use_mem_buffers;
}

#define BUF_INCR_SIZE   (NWORK * 2)
#define MAX( a, b)      (((a) > (b)) ? (a) : (b))

static char *   append_to_buffer(
    MEMBUF *    mem_buf_p,
    const char *    string,
    size_t      length
)
{
    if (mem_buf_p->bytes_avail < length + 1) {  /* Need to allocate more memory */
        size_t size = MAX( BUF_INCR_SIZE, length);

        if (mem_buf_p->buffer == NULL) {            /* 1st append   */
            mem_buf_p->size = size;
            mem_buf_p->bytes_avail = size;
            mem_buf_p->buffer = xmalloc( mem_buf_p->size);
            mem_buf_p->entry_pt = mem_buf_p->buffer;
        } else {
            mem_buf_p->size += size;
            mem_buf_p->bytes_avail += size;
            mem_buf_p->buffer = xrealloc( mem_buf_p->buffer, mem_buf_p->size);
            mem_buf_p->entry_pt = mem_buf_p->buffer + mem_buf_p->size
                    - mem_buf_p->bytes_avail;
        }
    }

    /* Append the string to the tail of the buffer  */
    memcpy( mem_buf_p->entry_pt, string, length);
    mem_buf_p->entry_pt += length;
    mem_buf_p->entry_pt[ 0] = '\0';     /* Terminate the string buffer  */
    mem_buf_p->bytes_avail -= length;

    return mem_buf_p->buffer;
}

static int  mem_putc(
    int     c,
    OUTDEST od
)
{
    char string[ 1];

    string[ 0] = (char) c;

    if (append_to_buffer( &(mem_buffers[ od]), string, 1) != NULL)
        return 0;
    else
        return !0;
}

static int  mem_puts(
    const char *    s,
    OUTDEST od
)
{
    if (append_to_buffer( &(mem_buffers[od]), s, strlen(s)) != NULL)
        return 0;
    else
        return !0;
}

char *  xcpp_get_mem_buffer(
    OUTDEST od
)
{
    return mem_buffers[ od].buffer;
}

#endif  /* XCPP_LIB */

#define DEST2FP(od) \
    (od == OUT) ? fp_out : \
    ((od == ERR) ? fp_err : \
    ((od == DBG) ? fp_debug : \
    (NULL)))

/*
 * The following xcpp_*() wrapper functions are intended to centralize
 * the output generated by XCPP.  They support memory buffer alternates to
 * each of the primary output streams: out, err, debug.  The memory buffer
 * output option would be used in a setup where XCPP has been built as a
 * function call - i.e. xcpp_lib_main().
 */

int    xcpp_lib_fputc(
    int     c,
    OUTDEST od
)
{
#if XCPP_LIB
    if (use_mem_buffers) {
        return mem_putc( c, od);
    } else {
#endif
        FILE *  stream = DEST2FP( od);

        return (stream != NULL) ? fputc( c, stream) : EOF;
#if XCPP_LIB
    }
#endif
}

int (* xcpp_fputc)( int c, OUTDEST od) = xcpp_lib_fputc;

int    xcpp_lib_fputs(
    const char *    s,
    OUTDEST od
)
{
#if XCPP_LIB
    if (use_mem_buffers) {
        return mem_puts( s, od);
    } else {
#endif
        FILE *  stream = DEST2FP( od);

        return (stream != NULL) ? fputs( s, stream) : EOF;
#if XCPP_LIB
    }
#endif
}

int (* xcpp_fputs)( const char * s, OUTDEST od) = xcpp_lib_fputs;

#include <stdarg.h>

int    xcpp_lib_fprintf(
    OUTDEST od,
    const char *    format,
    ...
)
{
    va_list ap;
    FILE *  stream = DEST2FP( od);

    if (stream != NULL) {
        int rc;

        va_start( ap, format);
#if XCPP_LIB
        if (use_mem_buffers) {
            static char     mem_buffer[ NWORK];

            rc = vsprintf( mem_buffer, format, ap);

            if (rc != 0) {
                rc = mem_puts( mem_buffer, od);
            }
        } else {
#endif
            rc = vfprintf( stream, format, ap);
#if XCPP_LIB
        }
#endif
        va_end( ap);

        return rc;

    } else {
        return EOF;
    }
}

int (* xcpp_fprintf)( OUTDEST od, const char * format, ...) = xcpp_lib_fprintf;

#if XCPP_LIB
void    xcpp_reset_def_out_func( void)
{
    xcpp_fputc = xcpp_lib_fputc;
    xcpp_fputs = xcpp_lib_fputs;
    xcpp_fprintf = xcpp_lib_fprintf;
}

void    xcpp_set_out_func(
    int (* func_fputc)( int c, OUTDEST od),
    int (* func_fputs)( const char * s, OUTDEST od),
    int (* func_fprintf)( OUTDEST od, const char * format, ...)
)
{
    xcpp_fputc = func_fputc;
    xcpp_fputs = func_fputs;
    xcpp_fprintf = func_fprintf;
}
#endif

int     get_unexpandable(
    int     c,                              /* First char of token  */
    int     diag                            /* Flag of diagnosis    */
)
/*
 * Get the next unexpandable token in the line, expanding macros.
 * Return the token type.  The token is written in work_buf[].
 * The once expanded macro is never expanded again.
 * Called only from the routines processing #if (#elif, #assert), #line and
 * #include directives in order to diagnose some subtle macro expansions.
 */
{
    DEFBUF *    defp = NULL;
    FILEINFO *  file;
    FILE *  fp = NULL;
    LINE_COL    line_col = { 0L, 0, 0L};
    int     token_type = NO_TOKEN;
    int     has_pragma;
    int     cplus17 = xcpp_mode == STD && cplus_val >= CPLUS17_VERSION;

    while (c != EOS && c != '\n') {
        fp = infile->fp;
        line_col.col = infile->bptr - infile->buffer - 1;
        line_col.presumed = presumed_line( line_col.col);
        token_type = scan_token( c, (workp = work_buf, &workp), work_end);
        if (cplus17 && fp == NULL && token_type == NAM
                && str_eq( identifier, "_Pragma") && is_macro( NULL)) {
            /* A pragma may replace a definition used by this scan. */
            defp = NULL;
            if (! execute_expanded_pragma()) {
                macro_line = MACRO_ERROR;
                return  NO_TOKEN;
            }
            c = skip_ws();
            continue;
        }
        if (token_type != NAM || fp == NULL || (defp = is_macro( NULL)) == NULL)
            break;
        expand_macro( defp, work_buf, work_end, line_col, & has_pragma);
                                                /* Expand macro     */
        if (has_pragma && (! cplus17 || defp->nargs == DEF_PRAGMA)) {
            cerror( "_Pragma operator found in directive line"      /* _E_  */
                    , NULL, 0L, NULL);
            if (cplus17) {
                macro_line = MACRO_ERROR;
                return  NO_TOKEN;
            }
        }
        file = unget_string( work_buf, defp->name);     /* Stack to re-read */
        c = skip_ws();                          /* Skip TOK_SEP     */
        if (file != infile && macro_line != MACRO_ERROR && (warn_level & 1)) {
            /* This diagnostic is issued even if "diag" is FALSE.   */
            cwarn( "Macro \"%s\" is expanded to 0 token"    /* _W1_ */
                    , defp->name, 0L, NULL);
            if (! option_flags.no_source_line)
                dump_a_def( "    macro", defp, FALSE, TRUE, fp_err);
        }
    }

    if (c == '\n' || c == EOS) {
        unget_ch();
        return  NO_TOKEN;
    }

    if (diag && fp == NULL && defp && (warn_level & 1)) {
        char    tmp[ NWORK + 16];
        char *  tmp_end = tmp + NWORK;
        char *  tmp_p;
        file = unget_string( infile->buffer, defp->name);   /* To diagnose  */
        c = get_ch();
        while (file == infile) {    /* Search the expanded macro    */
            if (scan_token( c, (tmp_p = tmp, &tmp_p), tmp_end) != NAM) {
                c = get_ch();
                continue;
            }
            if (standard && str_eq( identifier, "defined")) {
                cwarn( "Macro \"%s\" is expanded to \"defined\""    /* _W1_ */
                        , defp->name, 0L, NULL);
                break;
            }
            if (! standard && str_eq( identifier, "sizeof")) {
                cwarn( "Macro \"%s\" is expanded to \"sizeof\""     /* _W1_ */
                        , defp->name, 0L, NULL);
                break;
            }
            c = get_ch();
        }
        if (file == infile) {
            infile->bptr += strlen( infile->bptr);
            get_ch();
        }
        unget_ch();
        if (token_type == OPE) {
            unget_string( work_buf, NULL);  /* Set again 'openum'   */
            scan_token( get_ch(), (workp = work_buf, &workp), work_end);
        } else if (token_type == NAM) {
            /* The diagnostic scan may have seen later identifiers. */
            strcpy( identifier, work_buf);
        }
    }

    return  token_type;
}

void    skip_nl( void)
/*
 * Skip to the end of the current input line.
 */
{
    insert_sep = NO_SEP;
    while (infile && infile->fp == NULL) {  /* Stacked text         */
        infile->bptr += strlen( infile->bptr);
        get_ch();                           /* To the parent        */
    }
    if (infile)
        infile->bptr += strlen( infile->bptr);  /* Source line      */
}

int     skip_ws( void)
/*
 * Skip over horizontal whitespaces.
 */
{
    int     c;

    do {
        c = get_ch();
    } while (char_type[ c] & HSP);

    return  c;
}

#define MBMASK          0xFF    /* Mask to hide multibyte char      */

int     scan_token(
    int     c,                  /* The first character of the token */
    char ** out_pp,             /* Pointer to pointer to output buf */
    char *  out_end             /* End of output buffer             */
)
/*
 *   Scan the next token of any type.
 *   The token is written out to the specified buffer and the output pointer
 * is advanced.  Token is terminated by EOS.  Return the type of token.
 *   If the token is an identifier, the token is also in identifier[].
 *   If the token is a operator or punctuator, return OPE.
 *   If 'c' is token separator, then return SEP.
 *   If 'c' is not the first character of any known token and not a token
 * separator, return SPE.
 *   In POST_STD mode, inserts token separator (a space) between any tokens of
 * source.
 */
{
    char *  out = *out_pp;              /* Output pointer           */
    int     ch_type;                    /* Type of character        */
    int     token_type = 0;             /* Type of token            */
    int     raw = FALSE;                /* Raw string literal       */
    int     ch;

    if (standard)
        in_token = TRUE;                /* While a token is scanned */
    c = c & UCHARMAX;
    ch_type = char_type[ c] & MBMASK;

    switch (ch_type) {
    case LET:                           /* Probably an identifier   */
        switch (c) {
        case 'L':   case 'u':   case 'U':   case 'R':
            if (! standard)
                goto  ident;
            /* Possibly a prefix of string literal or character constant    */
            token_type = str_prefix( c, &out, &raw);
            if (token_type == 0)        /* Not a prefix             */
                goto  ident;
            c = get_ch();               /* The quotation mark       */
            break;                      /* Fall down to "case QUO:" */
        default:                        /* An identifier            */
ident:
            scan_id( c);
            out = stpcpy( out, identifier);
            token_type = NAM;
            break;
        }
        if (token_type == NAM)
            break;
        /* Else fall through    -- i.e. STR, WSTR, WCHR with a prefix   */
    case QUO:                   /* String or character constant     */
        if (raw)
            out = scan_raw_string( out, out_end, FALSE);
        else
            out = scan_quote( c, out, out_end, FALSE);
        if (token_type == 0) {                  /* Without prefix   */
            if (c == '"')
                token_type = STR;
            else
                token_type = CHR;
        }   /* Else STR, WSTR or WCHR   */
        if (cplus11) {
            /*
             * C++11: an identifier immediately following a string literal
             * or a character constant is the ud-suffix of the user-defined
             * literal, which is a part of the pp-token.
             */
            in_token = TRUE;        /* Was cleared by scan_quote()  */
            ch = get_ch();
            if ((char_type[ ch] & LET)
#if OK_UCN
                    || source_id_byte( ch)
                    || (ch == '\\' && xcpp_mode == STD
                        && ucn_digits( infile->bptr))
#endif
                    ) {
                scan_id( ch);
                out = stpcpy( out, identifier);
                if (*identifier != '_' && (warn_level & 2))
                    cwarn(
        "Literal suffix identifier \"%s\" not beginning with '_' is reserved"
                            , identifier, 0L, NULL);            /* _W2_ */
            } else {
                unget_ch();
            }
        }
        break;
    case DOT:
        ch = get_ch();
        unget_ch();
        if ((char_type[ ch] & DIG) == 0)        /* Operator '.' or '...'    */
            goto  operat;
        /* Else fall through    */
    case DIG:                           /* Preprocessing number     */
        out = (standard ? scan_number( c, out, out_end)
                : scan_number_prestd( c, out, out_end));
        token_type = NUM;
        break;
    case PUNC:
operat: out = scan_op( c, out);         /* Operator or punctuator   */
        token_type = OPE;       /* Number is set in global "openum" */
        break;
    default:                /* Special tokens or special characters */
#if OK_UCN
        if (source_id_byte( c))
            goto  ident;
        if (xcpp_mode == STD && c == '\\' && stdc2 && ucn_digits( infile->bptr))
            goto  ident;                /* Universal character name */
#endif
#if OK_MBIDENT
        if (xcpp_mode == STD && (char_type[ c] & mbchk) && stdc3) {
            char *  bptr = infile->bptr;
            mb_read( c, &infile->bptr, &out);
            infile->bptr = bptr;
            out = *out_pp;
            goto  ident;        /* An identifier with multi-byte characters */
            /* Mbchar cheking has been done in scan_quote() and others. */
        }
#endif
        if ((standard && (IS_CAT( c) || IS_ST_QUOTE( c))) || (char_type[ c] & SPA))
            token_type = SEP;       /* Token separator or magic char*/
        else
            token_type = SPE;
            /* Unkown token ($, @, multi-byte character or Latin    */
        *out++ = c;
        *out = EOS;
        break;
    }

    if (out_end < out)
        cfatal( "Buffer overflow scanning token \"%s\""     /* _F_  */
                , *out_pp, 0L, NULL);
    if (xcpp_debug & TOKEN)
        dump_token( token_type, *out_pp);
    if (xcpp_mode == POST_STD && token_type != SEP && infile->fp != NULL
            && (char_type[ *infile->bptr & UCHARMAX] & SPA) == 0)
        insert_sep = INSERT_SEP;    /* Insert token separator       */
    *out_pp = out;

    in_token = FALSE;               /* Token scanning has been done */
    return  token_type;
}

static int  str_prefix(
    int     c,                  /* First char of the token, already read    */
    char ** out_pp,             /* Pointer to pointer to output buf */
    int *   raw                 /* Set to TRUE for a raw string literal     */
)
/*
 * Check whether 'c' begins an encoding-prefix (L, u, U or u8) or a prefix
 * of raw string literal (R, LR, uR, UR or u8R) of a string literal or a
 * character constant.  u, U and u8 are the prefixes of C11 and C++11, R is
 * of C++11.  The u8 character literal was added in C++17.
 * If so, copy the prefix to the output buffer, leave infile->bptr
 * at the quotation mark and return the type of the token, else return 0
 * leaving the input untouched.  Called only in Standard mode.
 */
{
    char *  bp = infile->bptr;          /* The char next to 'c'     */
    char *  out = *out_pp;
    int     wide = TRUE;                /* L, u or U                */
    int     utf8 = FALSE;
    int     type;

    *raw = FALSE;
    *out++ = c;
    switch (c) {
    case 'u':
        if (! stdc4)
            return  0;
        if (*bp == '8') {                               /* u8       */
            *out++ = *bp++;
            wide = FALSE;
            utf8 = TRUE;
        }
        break;
    case 'U':
        if (! stdc4)
            return  0;
        break;
    case 'R':
        if (! cplus11)
            return  0;
        wide = FALSE;
        *raw = TRUE;
        break;
    default:                                            /* L        */
        break;
    }
    if (c != 'R' && *bp == 'R') {                   /* LR, uR, UR, u8R  */
        if (! cplus11)
            return  0;
        *out++ = *bp++;
        *raw = TRUE;
    }
    if (*bp == '"') {
        type = wide ? WSTR : STR;
    } else if (*bp == '\'' && ! *raw
            && (wide || (utf8 && cplus_val >= CPLUS17_VERSION))) {
        type = WCHR;
    } else {
        return  0;
    }
    infile->bptr = bp;
    *out_pp = out;
    return  type;
}

static int  is_raw_prefix(
    const char *    start,              /* Start of the parsed line */
    const char *    end,                /* Just before the '"'      */
    const char *    mb_end              /* End of last Shift-JIS character */
)
/*
 * Check whether the text ending at 'end' is a prefix of raw string literal
 * (R, LR, uR, UR or u8R) which begins a pp-token, i.e. whether the '"' at
 * 'end' opens a raw string literal of C++11.  Called from parse_line().
 */
{
    const char *    p = end;
    int     c;

    if (p <= start || *--p != 'R')
        return  FALSE;
    if (p > start && (*(p - 1) == 'L' || *(p - 1) == 'u' || *(p - 1) == 'U'))
        p--;
    else if (p - start >= 2 && *(p - 2) == 'u' && *(p - 1) == '8')
        p -= 2;
    if (p == mb_end)
        return  FALSE;
    if (p > start) {
        c = *(p - 1) & UCHARMAX;
        /* The prefix should not be a part of a preceding identifier,   */
        /* pp-number or user-defined literal.                           */
        if ((char_type[ c] & (LET | DIG)) || c == '"' || c == '\''
#if OK_UCN
                || source_id_byte( c)
#endif
                )
            return  FALSE;
    }
    return  TRUE;
}

static void scan_id(
    int     c                               /* First char of id     */
)
/*
 * Reads the next identifier and put it into identifier[].
 * The caller has already read the first character of the identifier.
 */
{
    char *      limit = identifier + IDMAX;
    static int      dollar_diagnosed = FALSE;   /* Flag of diagnosing '$'   */
#if OK_UCN
    size_t  extra_bytes = 0;            /* Bytes beyond character count */
    int     truncated = FALSE;
    int     count_chars = xcpp_mode == STD && cplus_val >= CPLUS17_VERSION;
#endif
#if OK_MBIDENT
    int     mb = 0;                     /* Count of MBCHAR  */
#endif
    size_t  len;                        /* Length of identifier     */
    char *  bp = identifier;
    char *  id_start;                   /* Start of the identifier  */

    if (c == IN_SRC) {                  /* Magic character  */
        *bp++ = c;
        if (SOURCE_TOKEN_INDEXED) {
            *bp++ = get_ch();           /* Its 2-bytes      */
            *bp++ = get_ch();           /*      argument    */
        }
        c = get_ch();
    }
    id_start = bp;
#if OK_UCN
    if (count_chars)
        limit = identifier + IDMAX_BYTES;
#endif

    do {
#if OK_UCN
        int     id_pos = bp == id_start ? UCN_ID_FIRST : UCN_ID_REST;
        int     room = ! truncated
                && (! count_chars || (size_t) (bp - id_start) - extra_bytes < IDMAX);

        if (source_id_byte( c)) {
            const char *    rest = infile->bptr;
            int     bytes = scan_source_id_char( c, id_pos);

            if (room && limit - bp >= bytes) {
                *bp++ = c;
                memcpy( bp, rest, bytes - 1);
                bp += bytes - 1;
                extra_bytes += bytes - 1;
            } else {
                truncated = TRUE;
            }
            goto  next_c;
        }
        if (xcpp_mode == STD && c == '\\' && stdc2) {
            int     cnt = ucn_digits( infile->bptr);
            char    spelling[ 10];

            if (! cnt)
                break;
            spelling[ 0] = '\\';
            spelling[ 1] = get_ch();
            if (scan_ucn( cnt, spelling + 2, id_pos) == NULL) {
                *bp = EOS;
                return;
            }
            if (room && limit - bp >= cnt + 2) {
                memcpy( bp, spelling, cnt + 2);
                bp += cnt + 2;
                extra_bytes += cnt + 1;
            } else {
                truncated = TRUE;
            }
            goto  next_c;
        }
        if (! room) {
            truncated = TRUE;
            goto  next_c;
        }
#endif  /* OK_UCN   */
        if (bp < limit)
            *bp++ = c;
#if OK_MBIDENT
        if (xcpp_mode == STD && (char_type[ c] & mbchk) && stdc3) {
            len = mb_read( c, &infile->bptr, &bp);
            if (len & MB_ERROR) {
                if (infile->fp)
                    cerror(
                    "Illegal multi-byte character sequence."    /* _E_  */
                            , NULL, 0L, NULL);
            } else {
                mb += len;
            }
        }
#endif  /* OK_MBIDENT   */
#if OK_UCN
next_c:
#endif
        c = get_ch();
    } while ((char_type[ c] & (LET | DIG))      /* Letter or digit  */
#if OK_UCN
            || source_id_byte( c)
            || (xcpp_mode == STD && c == '\\' && stdc2)
#endif
#if OK_MBIDENT
            || (xcpp_mode == STD && (char_type[ c] & mbchk) && stdc3)
#endif
        );

    unget_ch();
    *bp = EOS;

    if ((
#if OK_UCN
            (count_chars ? truncated : truncated || bp >= limit)
#else
            bp >= limit
#endif
            ) && (warn_level & 1))        /* Limit of token   */
        cwarn( "Too long identifier truncated to \"%s\""    /* _W1_ */
                , identifier, 0L, NULL);

    len = bp - identifier;
#if IDMAX > IDLEN90MIN
    /* UCN16, UCN32, MBCHAR are counted as one character for each.  */
#if OK_UCN
    if (xcpp_mode == STD)
        len -= extra_bytes;
#endif
#if OK_MBIDENT
    if (xcpp_mode == STD)
        len -= mb;
#endif
    if (standard && infile->fp && len > std_limits.id_len && (warn_level & 4))
        cwarn( "Identifier longer than %.0s%ld characters \"%s\""   /* _W4_ */
                , NULL, (long) std_limits.id_len, identifier);
#endif  /* IDMAX > IDLEN90MIN   */

    if (option_flags.dollar_in_name && dollar_diagnosed == FALSE
            && (warn_level & 2) && strchr( identifier, '$') != NULL) {
        cwarn( "'$' in identifier \"%s\"", identifier, 0L, NULL); /* _W2_ */
        dollar_diagnosed = TRUE;            /* Diagnose only once   */
    }
}

char *  scan_quote(
    int         delim,              /* ', " or < (header-name)      */
    char *      out,                /* Output buffer                */
    char *      out_end,            /* End of output buffer         */
    int         diag                /* Diagnostic should be output  */
)
/*
 * Scan off a string literal or character constant to the output buffer.
 * Report diagnosis if the quotation is terminated by newline or character
 * constant is empty (provided 'diag' is TRUE).
 * Return the next output pointer or NULL (on error).
 */
{
    const char * const      skip_line = ", skipped the line";   /* _E_  */
    const char * const      unterm_string
                        = "Unterminated string literal%s";
    const char * const      unterm_char
                        = "Unterminated character constant %s%.0ld%s";
    const char * const      empty_const
                        = "Empty character constant %s%.0ld%s";
    const char *    skip;
    size_t      len;
    int         c;
    char *      out_p = out;

    /* Set again in case of called from routines other than scan_token().   */
    if (standard)
        in_token = TRUE;
    *out_p++ = delim;
    if (delim == '<')
        delim = '>';

scan:
    while ((c = get_ch()) != EOS) {

#if MBCHAR
        if (char_type[ c] & mbchk) {
            /* First of multi-byte character (or shift-sequence)    */
            char *  bptr = infile->bptr;
            len = mb_read( c, &infile->bptr, (*out_p++ = c, &out_p));
            if (len & MB_ERROR) {
                if (infile->fp != NULL && compiling && diag) {
                    if (warn_level & 1) {
                        char *  buf;
                        size_t  chlen;
                        buf = xmalloc( chlen = infile->bptr - bptr + 2);
                        memcpy( buf, bptr, chlen - 1);
                        buf[ chlen - 1] = EOS;
                        cwarn(
    "Illegal multi-byte character sequence \"%s\" in quotation",    /* _W1_ */
                        buf, 0L, NULL);
                        free( buf);
                    }
                }
                continue;
            } else {        /* Valid multi-byte character (or sequence) */
                goto  chk_limit;
            }
        }
#endif
        if (c == delim) {
            break;
        } else if (c == '\\' && delim != '>') { /* In string literal    */
#if OK_UCN
            /* Keep possible header names intact until their use is known. */
            if (xcpp_mode == STD && stdc2
                    && !(cplus_val >= CPLUS17_VERSION && delim == '"'
                        && (diag || in_define || in_include || ! infile->fp))) {
                int         cnt;
                char *      tp;

                *out_p++ = c;
                if ((c = get_ch()) == 'u') {
                    cnt = 4;
                } else if (c == 'U') {
                    cnt = 8;
                } else {
                    goto  escape;
                }
                *out_p++ = c;
                if ((tp = scan_ucn( cnt, out_p, UCN_IN_LITERAL)) != NULL)
                    out_p = tp;
                /* Else error   */
                continue;       /* Error or not, anyway continue    */
            }
#endif  /* OK_UCN   */
            *out_p++ = c;                   /* Escape sequence      */
            c = get_ch();
escape:
#if MBCHAR
            if (char_type[ c] & mbchk) {
                                /* '\\' followed by multi-byte char */
                unget_ch();
                continue;
            }
#endif
            if (! standard && c == '\n') {  /* <backslash><newline> */
                out_p--;                    /* Splice the lines     */
                if (cat_line( TRUE) == NULL)        /* End of file  */
                    break;
                c = get_ch();
            }
        } else if (xcpp_mode == POST_STD && c == ' ' && delim == '>'
                && infile->fp == NULL) {
            continue;   /* Skip space possibly inserted by macro expansion  */
        } else if (c == '\n') {
            break;
        }
        if (diag && iscntrl( c) && ((char_type[ c] & SPA) == 0)
                && (warn_level & 1))
            cwarn(
            "Illegal control character %.0s0lx%02x in quotation"    /* _W1_ */
                    , NULL, (long) c, NULL);
        *out_p++ = c;
chk_limit:
        if (out_end < out_p) {
            *out_end = EOS;
            cfatal( "Too long quotation", NULL, 0L, NULL);  /* _F_  */
        }
    }

    if (c == '\n' || c == EOS)
        unget_ch();
    if (c == delim)
        *out_p++ = delim;
    *out_p = EOS;
    if (diag) {                         /* At translation phase 3   */
        skip = (infile->fp == NULL) ? NULL : skip_line;
        if (c != delim) {
            if (xcpp_mode == OLD_PREP   /* Implicit closing of quote*/
                    && (delim == '"' || delim == '\''))
                goto  done;
            if (delim == '"') {
                if (xcpp_mode != POST_STD && option_flags.lang_asm) {
                    /* STD, KR      */
                    /* Concatenate the unterminated string to the next line */
                    if (warn_level & 1)
                        cwarn( unterm_string
                                , ", catenated to the next line"    /* _W1_ */
                                , 0L, NULL);
                    if (cat_line( FALSE) != NULL)
                        goto  scan;         /* Splice the lines     */
                    /* Else end of file     */
                } else {
                    cerror( unterm_string, skip, 0L, NULL); /* _E_  */
                }
            } else if (delim == '\'') {
                if (xcpp_mode != POST_STD && option_flags.lang_asm) {
                    /* STD, KR      */
                    if (warn_level & 1)
                        cwarn( unterm_char, out, 0L, NULL); /* _W1_ */
                    goto  done;
                } else {
                    cerror( unterm_char, out, 0L, skip);    /* _E_  */
                }
            } else {
                cerror( "Unterminated header name %s%.0ld%s"        /* _E_  */
                        , out, 0L, skip);
            }
            out_p = NULL;
        } else if (delim == '\'' && out_p - out <= 2) {
            if (xcpp_mode != POST_STD && option_flags.lang_asm) {
                /* STD, KR      */
                if (warn_level & 1)
                    cwarn( empty_const, out, 0L, skip);     /* _W1_ */
            } else {
                cerror( empty_const, out, 0L, skip);        /* _E_  */
                out_p = NULL;
                goto  done;
            }
        } else if (xcpp_mode == POST_STD && delim == '>' && (warn_level & 2)) {
            cwarn(
        "Header-name enclosed by <, > is an obsolescent feature %s" /* _W2_ */
                    , out, 0L, skip);
        }
#if NWORK-2 > SLEN90MIN
        if (standard && out_p - out > std_limits.str_len && (warn_level & 4))
            cwarn( "Quotation longer than %.0s%ld bytes"    /* _W4_ */
                    , NULL, std_limits.str_len, NULL);
#endif
    }

done:
    in_token = FALSE;
    return  out_p;
}

static char *   cat_line(
    int     del_bsl         /* Delete the <backslash><newline> ?    */
)
/*
 * If del_bsl == TRUE:
 *     Delete <backslash><newline> sequence in string literal.
 * FALSE: Overwrite the <newline> with <backslash>'n'.
 * Return NULL on end of file.  Called only from scan_quote().
 * This routine is never called in POST_STD mode.
 */
{
    size_t  len;
    char *  save1, * save2;

    if (del_bsl) {          /* Delete the <backslash><newline>      */
        infile->bptr -= 2;
        len = infile->bptr - infile->buffer;
    } else {        /* Overwrite the <newline> with <backslash>'n'  */
        strcpy( infile->bptr, "\\n");
        len = strlen( infile->buffer);
    }
    save1 = save_string( infile->buffer);
    save2 = get_line( FALSE);   /* infile->buffer is overwritten    */
    if (save2 == NULL) {
        free( save1);
        return  NULL;
    }
    save2 = save_string( infile->buffer);
    memcpy( infile->buffer, save1, len);
    strcpy( infile->buffer + len, save2);               /* Catenate */
    free( save1);
    free( save2);
    if (! del_bsl)
        len -= 2;
    infile->bptr = infile->buffer + len;
    return  infile->bptr;
}

static const char * raw_pending = NULL; /* Reverted chars not yet returned  */
static int          raw_edit = 0;       /* Index into line_edits[]  */

static char *   scan_raw_string(
    char *      out,            /* Output buffer (after the prefix) */
    char *      out_end,        /* End of output buffer             */
    int         diag            /* Diagnostic should be output      */
)
/*
 * Scan a raw string literal of C++11 to the output buffer.  The prefix has
 * been copied to the buffer and the opening '"' has been read by the caller.
 *   When called from parse_line() on a source file ('diag' is TRUE), the
 * literal may span the physical lines, and the trigraph replacement and the
 * line splicing (translation phase 1 and 2) done on the lines are reverted
 * in the literal.  Otherwise the literal has been already reverted or has
 * been generated by macro expansion, and is copied as it is.
 *   Return the next output pointer, or NULL on error when 'diag' is TRUE.
 */
{
    const char * const  d_chars     /* Basic source characters in a delimiter */
            = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
              "_{}[]#<>%:;.?*+-/^&|~!=,\"'";
    const char * const  skip_line = ", skipped the line";   /* _E_  */
    char        term[ 19];          /* ')' + delimiter + '"'        */
    size_t      tlen = 0;
    size_t      pos;
    char *      out_p = out;
    char *      content;            /* Start of the r-char-sequence */
    int         revert = (diag && infile->fp != NULL);
                            /* Revert the conversions of phase 1 and 2  */
    int         spanned = FALSE;    /* The literal spans the lines  */
    int         cat_line = 0;
    int         c;

    if (standard)
        in_token = TRUE;
    raw_pending = NULL;
    raw_edit = 0;
    *out_p++ = '"';
    term[ tlen++] = ')';

    /*
     * d-char-sequence: at most 16 characters of the basic source character
     * set other than space, parentheses, backslash and control characters.
     */
    while ((c = raw_getc( revert)) != '(') {
        if (tlen > 16 || c == EOS || ! strchr( d_chars, c)) {
            if (c == '\n' || c == EOS)
                unget_ch();
            *out_p = EOS;
            if (diag) {
                if (tlen > 16)
                    cerror(
                "Too long delimiter of raw string literal %s%.0ld%s"    /* _E_  */
                            , out, 0L, skip_line);
                else
                    cerror(
        "Invalid character in delimiter of raw string literal %s%.0ld%s"    /* _E_  */
                            , out, 0L, skip_line);
                in_token = FALSE;
                return  NULL;
            }
            in_token = FALSE;
            return  out_p;
        }
        term[ tlen++] = c;
        *out_p++ = c;
    }
    *out_p++ = '(';
    term[ tlen++] = '"';
    content = out_p;

    /* r-char-sequence up to ')' delimiter '"'  */
    for (;;) {
        c = raw_getc( revert);
        if (c == EOS) {                     /* Unterminated literal */
            unget_ch();
            break;
        }
        *out_p++ = c;
        if (c == '"' && (size_t) (out_p - content) >= tlen
                && memcmp( out_p - tlen, term, tlen) == 0)
            goto  done;
        if (c == '\n' && revert && *infile->bptr == EOS) {
            /* End of the logical line: read the next physical line as it is */
            in_raw_string = TRUE;
            if (read_lines( infile->bptr, FALSE) == NULL) {
                in_raw_string = FALSE;
                break;                      /* End of file          */
            }
            in_raw_string = FALSE;
            spanned = TRUE;
            raw_newlines++;         /* The <newline> is output as it is */
        }
        if (out_end < out_p) {
            *out_end = EOS;
            cfatal( "Too long quotation", NULL, 0L, NULL);  /* _F_  */
        }
    }
    *out_p = EOS;
    in_token = FALSE;
    if (diag) {
        cerror( "Unterminated raw string literal%s"             /* _E_  */
                , infile->fp == NULL ? "" : skip_line, 0L, NULL);
        return  NULL;
    }
    return  out_p;

done:
    if (revert && spanned) {
        /*
         * The rest of the last physical line has not been converted yet.
         * Do the translation phase 1 and 2 on it, reading the following
         * lines if it ends with <backslash><newline>.
         */
        pos = (size_t) (infile->bptr - infile->buffer);
        if (phase_1_2( infile->bptr, &cat_line))
            read_lines( infile->bptr, FALSE);
        infile->bptr = infile->buffer + pos;
    }
    *out_p = EOS;
    in_token = FALSE;
    return  out_p;
}

static int  raw_getc(
    int     revert          /* Revert the conversions of phase 1 and 2  */
)
/*
 * Get the next character of a raw string literal.  When 'revert' is TRUE,
 * the trigraph replacement and the line splicing recorded in line_edits[]
 * are reverted: the deleted <backslash><newline> is supplied and the
 * converted character is returned as the original three characters.
 */
{
    static char tri[ 4] = "??";
    LINE_EDIT * edit;
    size_t      pos;

    if (raw_pending != NULL) {
        if (*raw_pending != EOS)
            return  *raw_pending++ & UCHARMAX;
        raw_pending = NULL;
    }
    if (revert) {
        pos = (size_t) (infile->bptr - infile->buffer);
        while (raw_edit < n_line_edits && line_edits[ raw_edit].pos < pos)
            raw_edit++;                 /* Edits before this literal    */
        if (raw_edit < n_line_edits && line_edits[ raw_edit].pos == pos) {
            edit = &line_edits[ raw_edit++];
            switch (edit->kind) {
            case EDIT_SPLICE:
                raw_pending = "\\\n";
                raw_newlines++;         /* The <newline> is output as it is */
                break;
            case EDIT_TRI_SPLICE:
                raw_pending = "?" "?/\n";
                raw_newlines++;
                break;
            default:                    /* EDIT_TRIGRAPH            */
                get_ch();               /* Skip the converted char  */
                tri[ 2] = edit->ch;
                raw_pending = tri;
                break;
            }
            return  *raw_pending++ & UCHARMAX;
        }
    }
    return  get_ch();
}

static char *   scan_number(
    int     c,                              /* First char of number */
    char *  out,                            /* Output buffer        */
    char *  out_end                 /* Limit of output buffer       */
)
/*
 * Read a preprocessing number.
 * By scan_token() we know already that the first c is from 0 to 9 or dot,
 * and if c is dot then the second character is digit.
 * Returns the advanced output pointer.
 * Note: preprocessing number permits non-numeric forms such as 3E+xy,
 *   which are used in stringization or token-concatenation.
 */
{
    char *      out_p = out;        /* Current output pointer       */

    do {
        *out_p++ = c;
        if (c == 'E' || c == 'e'    /* Sign should follow 'E', 'e', */
                || (stdc3 && (c == 'P' || c == 'p'))
                                            /* 'P' or 'p'.          */
                ) {
            c = get_ch();
            if (c == '+' || c == '-') {
                *out_p++ = c;
                c = get_ch();
            }
#if OK_UCN
        } else if (source_id_byte( c)) {
            const char *    rest = infile->bptr;
            int     bytes = scan_source_id_char( c, UCN_ID_REST);

            memcpy( out_p, rest, bytes - 1);
            out_p += bytes - 1;
            c = get_ch();
        } else if (xcpp_mode == STD && c == '\\' && stdc3) {
            int     cnt = ucn_digits( infile->bptr);
            char *  tp;

            if (! cnt) {
                out_p--;
                break;
            }
            *out_p++ = get_ch();
            if ((tp = scan_ucn( cnt, out_p, UCN_ID_REST)) == NULL)  /* Error    */
                break;
            else
                out_p = tp;
            c = get_ch();
#endif  /* OK_UCN   */
#if OK_MBIDENT
        } else if (xcpp_mode == STD && (char_type[ c] & mbchk) && stdc3) {
            len = mb_read( c, &infile->bptr, &out_p);
            if (len & MB_ERROR) {
                if (infile->fp)
                    cerror(
                    "Illegal multi-byte character sequence."    /* _E_  */
                            , NULL, 0L, NULL);
            }
#endif  /* OK_MBIDENT   */
        } else {
            c = get_ch();
        }
        /* C++14 pp-numbers allow an apostrophe followed by a digit
         * or a nondigit. Consume the pair as one grammar production.
         */
        while (c == '\'' && cplus_val >= 201402L
                && (char_type[ *infile->bptr & UCHARMAX] & (DIG | LET))) {
            *out_p++ = c;
            *out_p++ = get_ch();
            c = get_ch();
        }
    } while ((char_type[ c] & (DIG | DOT | LET))    /* Digit, dot or letter */
#if OK_UCN
            || source_id_byte( c)
            || (xcpp_mode == STD && c == '\\' && stdc3)
#endif
#if OK_MBIDENT
            || (xcpp_mode == STD && (char_type[ c] & mbchk) && stdc3)
#endif
        );

    *out_p = EOS;
    if (out_end < out_p)
        cfatal( "Too long pp-number token \"%s\""           /* _F_  */
                , out, 0L, NULL);
    unget_ch();
    return  out_p;
}

/* Original version of DECUS CPP with slight modifications, */
/* too exact for Standard preprocessing.                    */
static char *   scan_number_prestd(
    int         c,                          /* First char of number */
    char *      out,                        /* Output buffer        */
    char *      out_end             /* Limit of output buffer       */
)
/*
 * Process a number.  We know that c is from 0 to 9 or dot.
 * Algorithm from Dave Conroy's Decus C.
 * Returns the advanced output pointer.
 */
{
    char * const    out_s = out;            /* For diagnostics      */
    int             radix;                  /* 8, 10, or 16         */
    int             expseen;                /* 'e' seen in floater  */
    int             octal89;                /* For bad octal test   */
    int             dotflag;                /* TRUE if '.' was seen */

    expseen = FALSE;                        /* No exponent seen yet */
    octal89 = FALSE;                        /* No bad octal yet     */
    radix = 10;                             /* Assume decimal       */
    if ((dotflag = (c == '.')) != FALSE) {  /* . something?         */
        *out++ = '.';                       /* Always out the dot   */
        if ((char_type[(c = get_ch())] & DIG) == 0) {
                                            /* If not a float numb, */
            goto  nomore;                   /* All done for now     */
        }
    }                                       /* End of float test    */
    else if (c == '0') {                    /* Octal or hex?        */
        *out++ = c;                         /* Stuff initial zero   */
        radix = 8;                          /* Assume it's octal    */
        c = get_ch();                       /* Look for an 'x'      */
        if (c == 'x' || c == 'X') {         /* Did we get one?      */
            radix = 16;                     /* Remember new radix   */
            *out++ = c;                     /* Stuff the 'x'        */
            c = get_ch();                   /* Get next character   */
        }
    }
    while (1) {                             /* Process curr. char.  */
        /*
         * Note that this algorithm accepts "012e4" and "03.4"
         * as legitimate floating-point numbers.
         */
        if (radix != 16 && (c == 'e' || c == 'E')) {
            if (expseen)                    /* Already saw 'E'?     */
                break;                      /* Exit loop, bad nbr.  */
            expseen = TRUE;                 /* Set exponent seen    */
            radix = 10;                     /* Decimal exponent     */
            *out++ = c;                     /* Output the 'e'       */
            if ((c = get_ch()) != '+' && c != '-')
                continue;
        }
        else if (radix != 16 && c == '.') {
            if (dotflag)                    /* Saw dot already?     */
                break;                      /* Exit loop, two dots  */
            dotflag = TRUE;                 /* Remember the dot     */
            radix = 10;                     /* Decimal fraction     */
        }
        else {                              /* Check the digit      */
            switch (c) {
            case '8': case '9':             /* Sometimes wrong      */
                octal89 = TRUE;             /* Do check later       */
            case '0': case '1': case '2': case '3':
            case '4': case '5': case '6': case '7':
                break;                      /* Always ok            */

            case 'a': case 'b': case 'c': case 'd': case 'e': case 'f':
            case 'A': case 'B': case 'C': case 'D': case 'E': case 'F':
                if (radix == 16)            /* Alpha's are ok only  */
                    break;                  /* if reading hex.      */
            default:                        /* At number end        */
                goto done;                  /* Break from for loop  */
            }                               /* End of switch        */
        }                                   /* End general case     */
        *out++ = c;                         /* Accept the character */
        c = get_ch();                       /* Read another char    */
    }                                       /* End of scan loop     */

    if (out_end < out)                      /* Buffer overflow      */
        goto  nomore;
    /*
     * When we break out of the scan loop, c contains the first
     * character (maybe) not in the number.  If the number is an
     * integer, allow a trailing 'L' for long.  If not those, push
     * the trailing character back on the input stream.
     * Floating point numbers accept a trailing 'L' for "long double".
     */
done:
    if (! (dotflag || expseen)) {           /* Not floating point   */
        /*
         * We know that dotflag and expseen are both zero, now:
         *   dotflag signals "saw 'L'".
         */
        for (;;) {
            switch (c) {
            case 'l':
            case 'L':
                if (dotflag)
                    goto nomore;
                dotflag = TRUE;
                break;
            default:
                goto nomore;
            }
            *out++ = c;                     /* Got 'L' .            */
            c = get_ch();                   /* Look at next, too.   */
        }
    }

nomore: *out = EOS;
    if (out_end < out)
        goto  overflow;
    unget_ch();                             /* Not part of a number */
    if (octal89 && radix == 8 && (warn_level & 1))
        cwarn( "Illegal digit in octal number \"%s\""       /* _W1_ */
                , out_s, 0L, NULL);
    return  out;

overflow:
    cfatal( "Too long number token \"%s\"", out_s, 0L, NULL);       /* _F_  */
    return  out;
}

#if OK_UCN
/*
 * The ranges of characters allowed in an identifier by C11 Annex D.1 and
 * C++11 Annex E.1, and those not allowed as the first character of an
 * identifier by C11 Annex D.2 and C++11 Annex E.2.
 */
typedef struct ucn_range {
    long    lo;
    long    hi;
} UCN_RANGE;
static const UCN_RANGE  ucn_allowed[] = {
    { 0x00A8L, 0x00A8L }, { 0x00AAL, 0x00AAL }, { 0x00ADL, 0x00ADL },
    { 0x00AFL, 0x00AFL }, { 0x00B2L, 0x00B5L }, { 0x00B7L, 0x00BAL },
    { 0x00BCL, 0x00BEL }, { 0x00C0L, 0x00D6L }, { 0x00D8L, 0x00F6L },
    { 0x00F8L, 0x00FFL },
    { 0x0100L, 0x167FL }, { 0x1681L, 0x180DL }, { 0x180FL, 0x1FFFL },
    { 0x200BL, 0x200DL }, { 0x202AL, 0x202EL }, { 0x203FL, 0x2040L },
    { 0x2054L, 0x2054L }, { 0x2060L, 0x206FL },
    { 0x2070L, 0x218FL }, { 0x2460L, 0x24FFL }, { 0x2776L, 0x2793L },
    { 0x2C00L, 0x2DFFL }, { 0x2E80L, 0x2FFFL },
    { 0x3004L, 0x3007L }, { 0x3021L, 0x302FL }, { 0x3031L, 0x303FL },
    { 0x3040L, 0xD7FFL },
    { 0xF900L, 0xFD3DL }, { 0xFD40L, 0xFDCFL }, { 0xFDF0L, 0xFE44L },
    { 0xFE47L, 0xFFFDL },
    { 0x10000L, 0x1FFFDL }, { 0x20000L, 0x2FFFDL }, { 0x30000L, 0x3FFFDL },
    { 0x40000L, 0x4FFFDL }, { 0x50000L, 0x5FFFDL }, { 0x60000L, 0x6FFFDL },
    { 0x70000L, 0x7FFFDL }, { 0x80000L, 0x8FFFDL }, { 0x90000L, 0x9FFFDL },
    { 0xA0000L, 0xAFFFDL }, { 0xB0000L, 0xBFFFDL }, { 0xC0000L, 0xCFFFDL },
    { 0xD0000L, 0xDFFFDL }, { 0xE0000L, 0xEFFFDL }
};
static const UCN_RANGE  ucn_not_initial[] = {
    { 0x0300L, 0x036FL }, { 0x1DC0L, 0x1DFFL }, { 0x20D0L, 0x20FFL },
    { 0xFE20L, 0xFE2FL }
};

static int  in_ucn_ranges(
    const UCN_RANGE *   ranges,
    size_t  n_ranges,
    long    value
)
/*
 * Check whether the value is in one of the ranges.
 */
{
    size_t  i;

    for (i = 0; i < n_ranges; i++) {
        if (ranges[ i].lo <= value && value <= ranges[ i].hi)
            return  TRUE;
    }
    return  FALSE;
}

static int  source_id_byte( int c)
{
    return  c >= 0x80 && xcpp_mode == STD && cplus_val >= CPLUS17_VERSION
            && unicode_source_encoding( mbchar);
}

static int  scan_source_id_char( int c, int id_pos)
{
    unsigned long   value;
    int     bytes = decode_source_char( mbchar, c, infile->bptr, 3, &value);

    if (! bytes) {
        cerror( mbchar == UTF8 ? "Illegal UTF-8 sequence"
                : "Illegal multibyte identifier character", NULL, 0L, NULL);
        return  1;
    }
    if (infile->fp)
        check_id_char( value, id_pos);
    infile->bptr += bytes - 1;
    return  bytes;
}

static void check_id_char( unsigned long value, int id_pos)
{
    /* C11 Annex D, C++11 Annex E: characters in identifiers    */
    if (! in_ucn_ranges( ucn_allowed
            , sizeof (ucn_allowed) / sizeof (ucn_allowed[ 0])
            , (long) value))
        cerror(
    "UCN %.0s\"%08lx\" is not allowed in an identifier"     /* _E_  */
                , NULL, (long) value, NULL);
    else if (id_pos == UCN_ID_FIRST && in_ucn_ranges( ucn_not_initial
            , sizeof (ucn_not_initial) / sizeof (ucn_not_initial[ 0])
            , (long) value))
        cerror(
    "UCN %.0s\"%08lx\" cannot begin an identifier"          /* _E_  */
                , NULL, (long) value, NULL);
}

static int  ucn_digits( const char * suffix)
/* Return the digit count for a UCN beginning at the preceding backslash. */
{
    int     count;
    int     i;

    if (*suffix == 'u')
        count = 4;
    else if (*suffix == 'U')
        count = 8;
    else
        return  0;

    /* [lex.pptoken]: an incomplete UCN starts with a separate '\' token. */
    if (cplus_val >= CPLUS17_VERSION) {
        for (i = 1; i <= count; i++) {
            if (! isxdigit( (unsigned char) suffix[ i]))
                return  0;
        }
    }
    return  count;
}

static char *   scan_ucn(
    int     cnt,                            /* Bytes of sequence    */
    char *  out,                            /* Output buffer        */
    int     id_pos                  /* UCN_IN_LITERAL, UCN_ID_FIRST or  */
                                    /*  UCN_ID_REST                     */
)
/*
 * Scan an UCN sequence and put the sequence to 'out'.
 * Return the advanced pointer or NULL on failure.
 * This routine is never called in POST_STD mode.
 */
{
    uexpr_t value;                              /* Value of UCN     */
    int     i, c;

    value = 0L;
    for (i = 0; i < cnt; i++) {
        c = get_ch();
        if (! isxdigit( c)) {
            if (infile->fp)
                cerror( "Illegal UCN sequence"              /* _E_  */
                        , NULL, 0L, NULL);
                *out = EOS;
                unget_ch();
                return  NULL;
        }
        *out++ = cplus_val >= CPLUS17_VERSION ? c : tolower( c);
        c = tolower( c);
        c = (isdigit( c) ? (c - '0') : (c - 'a' + 10));
        value = (value << 4) | c;
    }
    if (infile->fp) {                           /* In source        */
        if ((value <= 0x9FL
                && value != 0x24L && value != 0x40L && value != 0x60L
                && (id_pos != UCN_IN_LITERAL || cplus_val < CPLUS17_VERSION))
                                    /* Basic source character       */
                || (stdc3 && (value >= 0xD800L && value <= 0xDFFFL))) {
                                    /* Reserved for special chars   */
            cerror( "UCN cannot specify the value %.0s\"%08lx\""    /* _E_  */
                    , NULL, (long) value, NULL);
        } else if (stdc4 && id_pos != UCN_IN_LITERAL) {
            check_id_char( (unsigned long) value, id_pos);
        }
    }
    return  out;
}
#endif  /* OK_UCN   */

static char *   scan_op(
    int     c,                          /* First char of the token  */
    char *  out                         /* Output buffer            */
)
/*
 * Scan C operator or punctuator into the specified buffer.
 * Return the advanced output pointer.
 * The code-number of the operator is stored to global variable 'openum'.
 * Note: '#' is not an operator nor a punctuator in other than directive line,
 *   nevertheless is handled as a punctuator in this cpp for convenience.
 */
{
    int     c2, c3, c4;

    *out++ = c;

    switch (c) {
    case '~':   openum = OP_COM;    break;
    case '(':   openum = OP_LPA;    break;
    case ')':   openum = OP_RPA;    break;
    case '?':   openum = OP_QUE;    break;
    case ';':    case '[':    case ']':    case '{':
    case '}':    case ',':
        openum = OP_1;
        break;
    default:
        openum = OP_2;                  /* Tentative guess          */
    }

    if (openum != OP_2) {               /* Single byte operators    */
        *out = EOS;
        return  out;
    }

    c2 = get_ch();                      /* Possibly two bytes ops   */
    *out++ = c2;

    switch (c) {
    case '=':
        openum = ((c2 == '=') ? OP_EQ : OP_1);          /* ==, =    */
        break;
    case '!':
        openum = ((c2 == '=') ? OP_NE : OP_NOT);        /* !=, !    */
        break;
    case '&':
        switch (c2) {
        case '&':   openum = OP_ANA;        break;      /* &&       */
        case '=':   /* openum = OP_2; */    break;      /* &=       */
        default :   openum = OP_AND;        break;      /* &        */
        }
        break;
    case '|':
        switch (c2) {
        case '|':   openum = OP_ORO;        break;      /* ||       */
        case '=':   /* openum = OP_2; */    break;      /* |=       */
        default :   openum = OP_OR;         break;      /* |        */
        }
        break;
    case '<':
        switch (c2) {
        case '<':   c3 = get_ch();
            if (c3 == '=') {
                openum = OP_3;                          /* <<=      */
                *out++ = c3;
            } else {
                openum = OP_SL;                         /* <<       */
                unget_ch();
            }
            break;
        case '=':   openum = OP_LE;         break;      /* <=       */
        case ':':                                   /* <: i.e. [    */
            if (xcpp_mode == STD && option_flags.dig
                    && ! (cplus11 && *infile->bptr == ':'
                        && *(infile->bptr + 1) != ':'
                        && *(infile->bptr + 1) != '>'))
                /* C++11: "<::" is "<" "::" unless followed by ':' or '>'  */
                openum = OP_LBRCK_D;
            else
                openum = OP_LT;
            break;
        case '%':                                   /* <% i.e. {    */
            if (xcpp_mode == STD && option_flags.dig)
                openum = OP_LBRACE_D;
            else
                openum = OP_LT;
            break;
        default :   openum = OP_LT;         break;      /* <        */
        }
        break;
    case '>':
        switch (c2) {
        case '>':   c3 = get_ch();
            if (c3 == '=') {
                openum = OP_3;                          /* >>=      */
                *out++ = c3;
            } else {
                openum = OP_SR;                         /* >>       */
                unget_ch();
            }
            break;
        case '=':   openum = OP_GE;     break;          /* >=       */
        default :   openum = OP_GT;     break;          /* >        */
        }
        break;
    case '#':
        if (standard && (in_define || macro_line))  /* in #define or macro  */
            openum = ((c2 == '#') ? OP_CAT : OP_STR);   /* ##, #    */
        else
            openum = OP_1;                              /* #        */
        break;
    case '+':
        switch (c2) {
        case '+':                                       /* ++       */
        case '=':   /* openum = OP_2; */    break;      /* +=       */
        default :   openum = OP_ADD;        break;      /* +        */
        }
        break;
    case '-':
        switch (c2) {
        case '-':                                       /* --       */
        case '=':                                       /* -=       */
            /* openum = OP_2;   */
            break;
        case '>':
            if (cplus_val) {
                if ((c3 = get_ch()) == '*') {           /* ->*      */
                    openum = OP_3;
                    *out++ = c3;
                } else {
                    /* openum = OP_2;   */
                    unget_ch();
                }
            }   /* else openum = OP_2;  */              /* ->       */
            /* else openum = OP_2;      */
            break;
        default :   openum = OP_SUB;        break;      /* -        */
        }
        break;
    case '%':
        switch (c2) {
        case '=':                           break;      /* %=       */
        case '>':                                   /* %> i.e. }    */
            if (xcpp_mode == STD && option_flags.dig)
                openum = OP_RBRACE_D;
            else
                openum = OP_MOD;
            break;
        case ':':
            if (xcpp_mode == STD && option_flags.dig) {
                if ((c3 = get_ch()) == '%') {
                    if ((c4 = get_ch()) == ':') {   /* %:%: i.e. ## */
                        openum = OP_DSHARP_D;
                        *out++ = c3;
                        *out++ = c4;
                    } else {
                        unget_ch();
                        unget_ch();
                        openum = OP_SHARP_D;        /* %: i.e. #    */
                    }
                } else {
                    unget_ch();
                    openum = OP_SHARP_D;            /* %: i.e. #    */
                }
                if (in_define) {                    /* in #define   */
                    if (openum == OP_DSHARP_D)
                        openum = OP_CAT;
                    else
                        openum = OP_STR;
                }
            } else {
                openum = OP_MOD;
            }
            break;
        default :   openum = OP_MOD;        break;      /* %        */
        }
        break;
    case '*':
        if (c2 != '=')                                  /* *        */
            openum = OP_MUL;
        /* else openum = OP_2;  */                      /* *=       */
        break;
    case '/':
        if (c2 != '=')                                  /* /        */
            openum = OP_DIV;
        /* else openum = OP_2;  */                      /* /=       */
        break;
    case '^':
        if (c2 != '=')                                  /* ^        */
            openum = OP_XOR;
        /* else openum = OP_2;  */                      /* ^=       */
        break;
    case '.':
        if (standard) {
            if (c2 == '.') {
                c3 = get_ch();
                if (c3 == '.') {
                    openum = OP_ELL;                    /* ...      */
                    *out++ = c3;
                    break;
                } else {
                    unget_ch();
                    openum = OP_1;
                }
            } else if (cplus_val && c2 == '*') {        /* .*       */
                /* openum = OP_2    */  ;
            } else {                                    /* .        */
                openum = OP_1;
            }
        } else {    
            openum = OP_1;
        }
        break;
    case ':':
        if (cplus_val && c2 == ':')                     /* ::       */
            /* openum = OP_2    */  ;
        else if (xcpp_mode == STD && c2 == '>' && option_flags.dig)
            openum = OP_RBRCK_D;                    /* :> i.e. ]    */
        else                                            /* :        */
            openum = OP_COL;
        break;
    default:                                    /* Never reach here */
        cfatal( "Bug: Punctuator is mis-implemented %.0s0lx%x"      /* _F_  */
                , NULL, (long) c, NULL);
        openum = OP_1;
        break;
    }

    switch (openum) {
    case OP_STR:
        if (xcpp_mode == STD && c == '%')    break;              /* %:   */
    case OP_1:
    case OP_NOT:    case OP_AND:    case OP_OR:     case OP_LT:
    case OP_GT:     case OP_ADD:    case OP_SUB:    case OP_MOD:
    case OP_MUL:    case OP_DIV:    case OP_XOR:    case OP_COM:
    case OP_COL:    /* Any single byte operator or punctuator       */
        unget_ch();
        out--;
        break;
    default:        /* Two or more bytes operators or punctuators   */
        break;
    }

    *out = EOS;
    return  out;
}

int     id_operator(
    const char *    name
)
/*
 * Check whether the name is identifier-like operator in C++.
 * Return the operator number if matched, return 0 if not matched.
 * Note: these identifiers are defined as macros in <iso646.h> in C95.
 * This routine is never called in POST_STD mode.
 */
{
    typedef struct  id_op {
        const char *    name;
        int             op_num;
    } ID_OP;

    ID_OP   id_ops[] = {
        { "and",    OP_ANA},
        { "and_eq", OP_2},
        { "bitand", OP_AND},
        { "bitor",  OP_OR},
        { "compl",  OP_COM},
        { "not",    OP_NOT},
        { "not_eq", OP_NE},
        { "or",     OP_ORO},
        { "or_eq",  OP_2},
        { "xor",    OP_XOR},
        { "xor_eq", OP_2},
        { NULL,     0},
    };

    ID_OP *     id_p = id_ops;

    while (id_p->name != NULL) {
        if (str_eq( name, id_p->name))
            return  id_p->op_num;
        id_p++;
    }
    return  0;
}

void    expanding(
    const char *    name,       /* The name of (nested) macro just expanded. */
    int             to_be_freed /* The name should be freed later.  */
)
/*
 * Remember used macro name for diagnostic.
 */
{
    if (exp_mac_ind < EXP_MAC_IND_MAX - 1) {
        exp_mac_ind++;
    } else {
        clear_exp_mac();
        exp_mac_ind++;
    }
    expanding_macro[ exp_mac_ind].name = name;
    expanding_macro[ exp_mac_ind].to_be_freed = to_be_freed;
}

void    clear_exp_mac( void)
/*
 * Initialize expanding_macro[] freeing names registered in
 * name_to_be_freed[].
 */
{
    int     i;

    for (i = 1; i < EXP_MAC_IND_MAX; i++) {
        if (expanding_macro[ i].to_be_freed) {
            free( (void *) expanding_macro[ i].name);
            expanding_macro[ i].to_be_freed = FALSE;
        }
    }
    exp_mac_ind = 0;
}

int     get_ch( void)
/*
 * Return the next character from a macro or the current file.
 * Always return the value representable by unsigned char.
 */
{
    int             len;
    int             c;
    FILEINFO *      file;

    /*
     * 'in_token' is set to TRUE while scan_token() is executed (and
     * scan_id(), scan_quote(), scan_number(), scan_ucn() and scan_op()
     * via scan_token()) in Standard mode to simplify tokenization.
     * Any token cannot cross "file"s.
     */
    if (in_token)
        return (*infile->bptr++ & UCHARMAX);

    if ((file = infile) == NULL)
        return  CHAR_EOF;                   /* End of all input     */

    if (xcpp_mode == POST_STD && file->fp) {        /* In a source file     */
        switch (insert_sep) {
        case NO_SEP:
            break;
        case INSERT_SEP:                /* Insert a token separator */
            insert_sep = INSERTED_SEP;      /* Remember this fact   */
            return  ' ';                    /*   for unget_ch().    */
        case INSERTED_SEP:                  /* Has just inserted    */
            insert_sep = NO_SEP;            /* Clear the flag       */
            break;
        }
    }
    if (! standard && squeezews) {
        if (*file->bptr == ' ')
            file->bptr++;                   /* Squeeze white spaces */
        squeezews = FALSE;
    }

    if (xcpp_debug & GETC) {
        xcpp_fprintf( DBG, "get_ch(%s) '%c' line %ld, bptr = %d, buffer"
            , file->fp ? cur_fullname : file->real_fname ? file->real_fname
            : file->filename ? file->filename : "NULL"
            , *file->bptr & UCHARMAX
            , src_line, (int) (file->bptr - file->buffer));
        dump_string( NULL, file->buffer);
        dump_unget( "get entrance");
    }

    /*
     * Read a character from the current input logical line or macro.
     * At EOS, either finish the current macro (freeing temporary storage)
     * or get another logical line by parse_line().
     * At EOF, exit the current file (#included) or, at EOF from the XCPP input
     * file, return CHAR_EOF to finish processing.
     * The character is converted to int with no sign-extension.
     */
    if ((c = (*file->bptr++ & UCHARMAX)) != EOS) {
        if (standard)
            return  c;                      /* Just a character     */
        if (! in_string && c == '\\' && *file->bptr == '\n'
                && in_define        /* '\\''\n' is deleted in #define line, */
                    /*   provided the '\\' is not the 2nd byte of mbchar.   */
                && ! last_is_mbchar( file->buffer, strlen( file->buffer) - 2
                && ! keep_spaces)
            ) {
            if (*(file->bptr - 2) == ' ')
                squeezews = TRUE;
        } else {
            return  c;
        }
    }

    /*
     * Nothing in current line or macro.  Get next line (if input from a
     * file), or do end of file/macro processing, and reenter get_ch() to
     * restart from the top.
     */
    if (file->fp &&                         /* In source file       */
            parse_line() != NULL)           /* Get line from file   */
        return  get_ch();
    /*
     * Free up space used by the (finished) file or macro and restart
     * input from the parent file/macro, if any.
     */
    infile = file->parent;                  /* Unwind file chain    */
    free( file->buffer);                    /* Free buffer          */
    if (infile == NULL) {                   /* If at end of input   */
        free( file->filename);
        free( file->src_dir);
        free( file);    /* full_fname is the same with filename for main file*/
        return  CHAR_EOF;                   /* Return end of file   */
    }
    if (file->fp) {                         /* Source file included */
        free( file->filename);              /* Free filename        */
        free( file->src_dir);               /* Free src_dir         */
        fclose( file->fp);                  /* Close finished file  */
        /* Do not free file->real_fname and file->full_fname        */
        cur_fullname = infile->full_fname;
        cur_fname = infile->real_fname;     /* Restore current fname*/
        if (infile->pos != 0L) {            /* Includer was closed  */
            infile->fp = reopen_source( infile);
            if (! infile->fp)
                cfatal( "Can't reopen source file \"%s\"", cur_fullname, 0L, NULL);
            fseek( infile->fp, infile->pos, SEEK_SET);
        }   /* Re-open the includer and restore the file-position   */
        len = (int) (infile->bptr - infile->buffer);
        infile->buffer = xrealloc( infile->buffer, NBUFF);
            /* Restore full size buffer to get the next line        */
        infile->bptr = infile->buffer + len;
        src_line = infile->line;            /* Reset line number    */
        inc_dirp = infile->dirp;            /* Includer's directory */
#if XCPP_LIB
        xcpp_set_out_func( infile->last_fputc, infile->last_fputs,
                           infile->last_fprintf);
#endif
        include_nest--;
        src_line++;                         /* Next line to #include*/
        sharp( NULL, infile->include_opt ? 1 : (file->include_opt ? 0 : 2));
            /* Need a #line now.  Marker depends on include_opt.    */
            /* The file of include_opt should be marked as 1.       */
            /* Else if returned from include_opt file, it is the    */
            /* main input file, and should not be marked.           */
            /* Else, it is normal includer file, and marked as 2.   */
        src_line--;
        newlines = 0;                       /* Clear the blank lines*/
        if (xcpp_debug & MACRO_CALL)    /* Should be re-initialized */
            com_cat_line.last_line = bsl_cat_line.last_line = 0L;
    } else if (file->filename) {            /* Expanding macro      */
        if (macro_name)     /* file->filename should be freed later */
            expanding( file->filename, TRUE);
        else
            free( file->filename);
    }
    free( file);                            /* Free file space      */
    return  get_ch();                       /* Get from the parent  */
}

long    presumed_line( size_t offset)
/*
 * Report the source line of a token after phase 3 changed the buffer.
 */
{
    if (TRACK_PRESUMED_LINES && infile == parsed_file && offset < parsed_length)
        return  parsed_lines[ offset];
    return  src_line;
}

const char *    header_name_end( const char * name, int delim)
/*
 * Look for the closing delimiter of a directly written header name.
 */
{
    const char *    end = strpbrk( name, delim == '<' ? ">\n" : "\"\n");

    return  end && *end != '\n' ? end : NULL;
}

typedef struct {
    const char *    start;
    size_t          len;
} HEADER_PROBE_ARG;

static int  header_probe_name_byte( int c)
/* Include raw multibyte and UCN spellings in macro lookups. */
{
    return  c >= 0x80 || c == '\\' || (char_type[ c] & (LET | DIG));
}

static int  header_probe_parameter( const char ** cursor)
{
    const char *    p = *cursor;
    int             index = *p++ == MAC_PARM_256 ? 255 : (*p++ & UCHARMAX) - 1;

    *cursor = p;
    return  index;
}

typedef struct {
    char *          text;
    size_t          used;
} HEADER_PROBE_STORAGE;

static int  header_probe_expand(
    HEADER_PROBE_ARG * token,
    HEADER_PROBE_STORAGE * storage,
    int             depth
);

static int  header_probe_name( HEADER_PROBE_ARG part)
{
    size_t  i;

    for (i = 0; i < part.len; i++) {
        if (! header_probe_name_byte( part.start[ i] & UCHARMAX))
            return  FALSE;
    }
    return  TRUE;
}

static int  header_probe_arg_byte( int c)
/* Leave punctuation in an argument that may be discarded by the callee. */
{
    return  header_probe_name_byte( c) || (char_type[ c] & (HSP | DOT | PUNC));
}

static const char *  header_probe_literal_end(
    const char *    start,
    const char *    quote,
    const char *    end
)
/* Skip a literal already read by the source lexer, without rescanning escapes. */
{
    const char *    p = quote + 1;
    int     delim = *quote;

    if (delim == '"' && is_raw_prefix( start, quote, NULL)) {
        const char *    open = p;
        size_t          len;

        while (open < end && *open != '(' && open - p <= 16)
            open++;
        len = open - p;
        if (open == end || len > 16)
            return  NULL;
        for (open++; (size_t) (end - open) >= len + 2; open++) {
            if (*open == ')' && open[ len + 1] == '"' && memcmp( open + 1, p, len) == 0)
                return  open + len + 2;
        }
        return  NULL;
    }
    while (p < end) {
        int     c = *p++ & UCHARMAX;

        if (c == delim)
            return  p;
        if (c == '\\' && p < end) {
            if (mbchar != SJIS || (*p & UCHARMAX) < 0x80)
                p++;
        } else if (mbchar == SJIS && c >= 0x80) {
            unsigned long   value;
            int     bytes = decode_source_char( mbchar, c, p, end - p, &value);

            if (bytes > 1)
                p += bytes - 1;
        }
    }
    return  NULL;
}

static const char *  header_probe_token_end(
    const char *    start,
    const char *    p,
    const char *    end
)
/* Skip identifier and pp-number bodies so apostrophe separators stay inside. */
{
    int     c = *p & UCHARMAX;

    if (char_type[ c] & QUO)
        return  header_probe_literal_end( start, p, end);
    if ((char_type[ c] & DIG) || (c == '.' && p + 1 < end
            && (char_type[ p[ 1] & UCHARMAX] & DIG))) {
        do {
            c = *p++ & UCHARMAX;
            if (p < end && (c == 'e' || c == 'E' || c == 'p' || c == 'P')
                    && (*p == '+' || *p == '-'))
                p++;
            if (end - p >= 2 && *p == '\''
                    && (char_type[ p[ 1] & UCHARMAX] & (LET | DIG)))
                p++;
        } while (p < end && (*p == '.' || header_probe_name_byte( *p & UCHARMAX)));
        return  p;
    }
    if (header_probe_name_byte( c)) {
        do {
            p++;
        } while (p < end && header_probe_name_byte( *p & UCHARMAX));
        return  p;
    }
    return  p + 1;
}

static int  header_probe_save(
    HEADER_PROBE_ARG * result,
    const char *    spelling,
    size_t          len,
    HEADER_PROBE_STORAGE * storage
)
{
    if (len > NWORK - storage->used)
        return  FALSE;
    if (! storage->text)
        storage->text = xmalloc( NWORK);
    result->start = storage->text + storage->used;
    result->len = len;
    memcpy( storage->text + storage->used, spelling, len);
    storage->used += len;
    return  TRUE;
}

static const char *  header_probe_arg_end( const char * start, const char * end)
/* Find a top-level comma, leaving nested calls in their argument spans. */
{
    size_t  nested = 0;
    const char *    p = start;

    while (p < end) {
        int     c = *p & UCHARMAX;

        if (c == ',' && nested == 0)
            break;
        if (c == '(')
            nested++;
        else if (c == ')') {
            if (nested == 0)
                return  NULL;
            nested--;
        } else if (IS_MAC_PARM( c)) {
            header_probe_parameter( &p);
            continue;
        } else if (c != ',' && ! header_probe_arg_byte( c) && ! (char_type[ c] & QUO)) {
            return  NULL;
        }
        p = header_probe_token_end( start, p, end);
        if (! p)
            return  NULL;
    }
    return  nested == 0 ? p : NULL;
}

static int  header_probe_substitute(
    HEADER_PROBE_ARG * arg,
    const HEADER_PROBE_ARG * params,
    int             nparams,
    HEADER_PROBE_STORAGE * storage,
    int             depth
)
/* Substitute parameters appearing inside a forwarded call. */
{
    const char *    p = arg->start;
    const char *    end = p + arg->len;
    char *          text;
    size_t          len;
    int             result = FALSE;

    while (p < end && ! IS_MAC_PARM( *p)) {
        p = header_probe_token_end( arg->start, p, end);
        if (! p)
            return  FALSE;
    }
    if (p == end)
        return  TRUE;
    len = p - arg->start;
    if (len > NWORK)
        return  FALSE;
    text = xmalloc( NWORK);
    memcpy( text, arg->start, len);
    while (p < end) {
        if (IS_MAC_PARM( *p)) {
            int     index = header_probe_parameter( &p);
            HEADER_PROBE_ARG    value;

            if (index < 0 || nparams <= index)
                goto  done;
            value = params[ index];
            if (! header_probe_expand( &value, storage, depth)
                    || NWORK - len < 2 || value.len > NWORK - len - 2)
                goto  done;
            text[ len++] = ' ';
            memcpy( text + len, value.start, value.len);
            len += value.len;
            text[ len++] = ' ';
        } else {
            const char *    next = header_probe_token_end( arg->start, p, end);

            if (! next || (size_t) (next - p) > NWORK - len)
                goto  done;
            memcpy( text + len, p, next - p);
            len += next - p;
            p = next;
        }
    }
    result = header_probe_save( arg, text, len, storage);
done:
    free( text);
    return  result;
}

static int  header_probe_args(
    const char *    start,
    const char *    end,
    HEADER_PROBE_ARG * args,
    const HEADER_PROBE_ARG * params,
    int             nparams,
    HEADER_PROBE_STORAGE * storage,
    int             depth
)
/* Retain raw arguments for ##; prescan parameters when forwarding them. */
{
    int     count = 0;

    while (start < end && (char_type[ *start & UCHARMAX] & HSP))
        start++;
    args[ 0].start = start;
    args[ 0].len = 0;
    if (start == end)
        return  0;

    for (;;) {
        if (start < end && IS_MAC_PARM( *start)) {
            int     index = header_probe_parameter( &start);

            if (index < 0 || nparams <= index)
                return  -1;
            args[ count] = params[ index];
            if (! header_probe_expand( &args[ count], storage, depth))
                return  -1;
        } else {
            const char *    part = start;
            const char *    last;

            start = header_probe_arg_end( part, end);
            if (! start)
                return  -1;
            last = start;
            while (last > part && (char_type[ last[ -1] & UCHARMAX] & HSP))
                last--;
            args[ count].start = part;
            args[ count].len = last - part;
            if (! header_probe_substitute( &args[ count], params, nparams, storage, depth))
                return  -1;
        }
        count++;
        while (start < end && (char_type[ *start & UCHARMAX] & HSP))
            start++;
        if (start == end)
            return  count;
        if (*start++ != ',' || count == NMACPARS)
            return  -1;
        while (start < end && (char_type[ *start & UCHARMAX] & HSP))
            start++;
    }
}

static int  header_probe_paste(
    const char *    repl,
    const HEADER_PROBE_ARG * args,
    int             count,
    HEADER_PROBE_ARG * result,
    HEADER_PROBE_STORAGE * storage
)
/* Recognize a replacement list that pastes its fragments into one name. */
{
    char        spelling[ IDMAX_BYTES];
    size_t      size = 0;
    int         pasted = FALSE;

    for (;;) {
        HEADER_PROBE_ARG    part;

        part.start = repl;
        if (IS_MAC_PARM( *repl)) {
            int     index = header_probe_parameter( &repl);

            if (index < 0 || count <= index)
                return  FALSE;
            part = args[ index];
            if (! header_probe_name( part))
                return  FALSE;
        } else {
            while (header_probe_name_byte( *repl & UCHARMAX))
                repl++;
            part.len = repl - part.start;
            if (part.len == 0)
                return  FALSE;
        }
        if (part.len > sizeof (spelling) - size)
            return  FALSE;
        memcpy( spelling + size, part.start, part.len);
        size += part.len;
        while (char_type[ *repl & UCHARMAX] & HSP)
            repl++;
        if (! IS_CAT( *repl))
            break;
        pasted = TRUE;
        do {
            repl++;
        } while (char_type[ *repl & UCHARMAX] & HSP);
    }
    return  pasted && *repl == EOS && header_probe_save( result, spelling, size, storage);
}

static int  header_probe_call(
    HEADER_PROBE_ARG token,
    HEADER_PROBE_ARG * name,
    HEADER_PROBE_ARG * args,
    const HEADER_PROBE_ARG * params,
    int             nparams,
    HEADER_PROBE_STORAGE * storage,
    int             depth
)
/* Recognize a single call, possibly forwarding parameters. */
{
    const char *    p = token.start;
    const char *    end = p + token.len;

    while (p < end && header_probe_name_byte( *p & UCHARMAX))
        p++;
    name->start = token.start;
    name->len = p - token.start;
    while (p < end && (char_type[ *p & UCHARMAX] & HSP))
        p++;
    if (name->len == 0 || p == end || *p++ != '(' || p == end || *--end != ')')
        return  -1;
    return  header_probe_args( p, end, args, params, nparams, storage, depth);
}

static const DEFBUF *  header_probe_lookup( HEADER_PROBE_ARG name)
{
    char    spelling[ IDMAX_BYTES];

    if (name.len == 0 || name.len >= sizeof (spelling))
        return  NULL;
    memcpy( spelling, name.start, name.len);
    spelling[ name.len] = EOS;
    return  look_id( spelling);
}

static int  header_probe_expand(
    HEADER_PROBE_ARG * token,
    HEADER_PROBE_STORAGE * storage,
    int             depth
)
/* Resolve an identifier or a single call without executing the directive. */
{
    HEADER_PROBE_ARG    args[ NMACPARS];
    HEADER_PROBE_ARG    next[ NMACPARS];
    HEADER_PROBE_ARG    name = *token;
    int     nargs = -1;

    if (depth >= RESCAN_LIMIT)
        return  FALSE;
    if (! header_probe_name( name)) {
        nargs = header_probe_call( *token, &name, args, NULL, 0, storage, depth + 1);
        if (nargs < 0)
            return  FALSE;
    }
    for (; depth < RESCAN_LIMIT; depth++) {
        const DEFBUF *  defp = header_probe_lookup( name);
        HEADER_PROBE_ARG    repl;
        int     count = 0;

        if (! defp || (defp->nargs >= 0 && nargs < 0)) {
            *token = name;
            return  nargs < 0;
        }
        if (*defp->repl == DEF_MAGIC)
            return  FALSE;
        if (defp->nargs != DEF_NOARGS) {
            int     params = defp->nargs & ~AVA_ARGS;

            if (defp->nargs < 0 || nargs < 0)
                return  FALSE;
            count = nargs == 0 && params == 1 ? 1 : nargs;
            if (count != params)
                return  FALSE;
            nargs = -1;
        }

        if (header_probe_paste( defp->repl, args, count, &name, storage))
            continue;

        repl.start = defp->repl;
        repl.len = strlen( repl.start);
        if (header_probe_name( repl)) {
            name = repl;
        } else if (IS_MAC_PARM( *repl.start)) {
            const char *    end = repl.start;
            int     index = header_probe_parameter( &end);

            if (*end != EOS || index < 0 || count <= index)
                return  FALSE;
            *token = args[ index];
            return  header_probe_expand( token, storage, depth + 1);
        } else {
            if (nargs >= 0)
                return  FALSE;
            nargs = header_probe_call( repl, &name, next, args, count, storage, depth + 1);
            if (nargs < 0)
                return  FALSE;
            memcpy( args, next, (nargs ? nargs : 1) * sizeof (*args));
        }
    }
    return  FALSE;
}

static int  header_probe_operator( const char * start, const char * end)
{
    static const char   probe[] = "__has_include";
    HEADER_PROBE_ARG    name = { start, end - start};
    HEADER_PROBE_STORAGE    storage = { NULL, 0};
    int     result;

    if (name.len == sizeof (probe) - 1 && memcmp( start, probe, name.len) == 0)
        return  TRUE;
    result = header_probe_expand( &name, &storage, 0)
            && name.len == sizeof (probe) - 1
            && memcmp( name.start, probe, name.len) == 0;
    free( storage.text);
    return  result;
}

static const char *  header_probe_call_open( const char * start, const char * end)
/* Match the final ')' with a forward scan when the prefix contains a literal. */
{
    const char **   openings = (const char **) xmalloc(
            (end - start) * sizeof (*openings));
    const char *    p = start;
    const char *    opener = NULL;
    size_t          depth = 0;

    while (p < end) {
        if (*p == '(')
            openings[ depth++] = p;
        else if (*p == ')' && depth) {
            opener = openings[ --depth];
            if (p + 1 == end)
                break;
        }
        p = header_probe_token_end( start, p, end);
        if (! p)
            break;
    }
    free( openings);
    return  p == end - 1 ? opener : NULL;
}

static int  starts_header_name(
    const char *    start,
    const char *    end,
    const char *    prev_header_end
)
/*
 * The parsed prefix ends just before '<' or '"'. Inside a header name,
 * characters that would begin a comment or escape belong to the name.
 */
{
    const char *    directive;
    const char *    operand;
    const char *    operator_end;
    size_t          len;

    while (start < end && (char_type[ *start & UCHARMAX] & HSP))
        start++;
    if (start < end && *start == '#')
        start++;
    else if (option_flags.dig && end - start >= 2
            && start[ 0] == '%' && start[ 1] == ':')
        start += 2;
    else
        return  FALSE;
    while (start < end && (char_type[ *start & UCHARMAX] & HSP))
        start++;
    directive = start;
    while (start < end && (char_type[ *start & UCHARMAX] & (LET | DIG)))
        start++;
    len = start - directive;
    while (start < end && (char_type[ *start & UCHARMAX] & HSP))
        start++;
    if ((len == 7 && memcmp( directive, "include", 7) == 0)
            || (len == 12 && memcmp( directive, "include_next", 12) == 0))
        return  start == end;
    if (! ((len == 2 && memcmp( directive, "if", 2) == 0)
            || (len == 4 && memcmp( directive, "elif", 4) == 0)))
        return  FALSE;

    while (start < end && (char_type[ end[ -1] & UCHARMAX] & HSP))
        end--;
    if (start == end || *--end != '(')
        return  FALSE;
    while (start < end && (char_type[ end[ -1] & UCHARMAX] & HSP))
        end--;
    operator_end = end;
    if (start < end && end[ -1] == ')') {
        size_t  nested = 1;

        end--;
        while (start < end && nested) {
            int     c = *--end & UCHARMAX;

            if (c == ')')
                nested++;
            else if (c == '(')
                nested--;
            else if (char_type[ c] & QUO) {
                /* The previous literal header may contain unpaired quotes. */
                const char *    from = prev_header_end ? prev_header_end : start;

                end = header_probe_call_open( from, operator_end);
                if (! end)
                    return  FALSE;
                nested = 0;
            } else if (c != ',' && ! header_probe_arg_byte( c))
                return  FALSE;
        }
        if (nested)
            return  FALSE;
        while (start < end && (char_type[ end[ -1] & UCHARMAX] & HSP))
            end--;
    }
    operand = end;
    while (operand > start && header_probe_name_byte( operand[ -1] & UCHARMAX))
        operand--;
    return  operand < end && header_probe_operator( operand, operator_end);
}

static char *   parse_line( void)
/*
 * ANSI (ISO) C: translation phase 3.
 * Parse a logical line.
 * Check illegal control characters.
 * Check unterminated string literal, character constant or comment.
 * Convert each comment to one space (or spaces of the comment length on
 * 'keep_spaces' mode)..
 * Squeeze succeding white spaces other than <newline> (including comments) to
 * one space (unless keep_spaces == TRUE).
 * The lines might be spliced by comments which cross the lines.
 */
{
    char *      temp;                       /* Temporary buffer     */
    char *      limit;                      /* Buffer end           */
    char *      tp;     /* Current pointer into temporary buffer    */
    char *      sp;                 /* Pointer into input buffer    */
    size_t      com_size;
    long        input_line;
    long        before_comment;
    int         edit = 0;
    int         track_lines = TRACK_PRESUMED_LINES;
    int         c;
    const char *    mb_end = NULL;
    const char *    header_end = NULL;
    int         in_ident = FALSE;
    int         after_number = FALSE;
    int         cplus14 = standard && cplus_val >= 201402L;

    parsed_file = NULL;
    if ((sp = get_line( FALSE)) == NULL)    /* Next logical line    */
        return  NULL;                       /* End of a file        */
    if (in_asm) {                           /* In #asm block        */
        while (char_type[ *sp++ & UCHARMAX] & SPA)
            ;
        if (*--sp == '#')                   /* Directive line       */
            infile->bptr = sp;
        return  infile->bptr;               /* Don't tokenize       */
    }
    tp = temp = xmalloc( (size_t) NBUFF);
    limit = temp + NBUFF - 2;
    input_line = logical_start_line;

    while (char_type[ c = *sp++ & UCHARMAX] & HSP) {
        if (xcpp_mode != POST_STD)
            /* Preserve line top horizontal white spaces    */
            /*      as they are for human-readability       */
            *tp++ = c;
        /* Else skip the line top spaces    */
    }
    sp--;

    while ((c = *sp++ & UCHARMAX) != '\n') {
        int     follows_number = after_number;

        after_number = FALSE;
        if (track_lines) {
            while (edit < n_line_edits
                    && line_edits[ edit].pos <= (size_t) (sp - infile->buffer - 1)) {
                if (line_edits[ edit].next_line)
                    input_line = line_edits[ edit].next_line;
                edit++;
            }
            parsed_lines[ tp - temp] = input_line;
        }

#if OK_UCN
        if (mbchar == SJIS && source_id_byte( c)) {
            unsigned long   value;
            int     bytes = decode_source_char( mbchar, c, sp, 3, &value);

            if (bytes) {
                if (limit - tp < bytes)
                    cfatal( "Too long source line", NULL, 0L, NULL);
                *tp++ = c;
                memcpy( tp, sp, bytes - 1);
                tp += bytes - 1;
                sp += bytes - 1;
                mb_end = tp;
                in_ident = TRUE;
                continue;
            }
        }
#endif
        if (cplus14) {
            int     type = char_type[ c];

            /* Consume pp-numbers before treating apostrophes as quotes. */
            if ((! in_ident && (type & DIG))
                    || (c == '.' && (char_type[ *sp & UCHARMAX] & DIG))) {
                infile->bptr = sp;
                in_token = TRUE;
                tp = scan_number( c, tp, limit);
                in_token = FALSE;
                sp = infile->bptr;
                in_ident = FALSE;
                after_number = TRUE;
                continue;
            }
            in_ident = (type & LET) || (in_ident && (type & DIG));
#if OK_UCN
            in_ident |= source_id_byte( c);
#endif
        }

        if ((c == '<' || c == '"') && xcpp_mode == STD && cplus_val >= CPLUS17_VERSION
                && starts_header_name( temp, tp, header_end)) {
            const char *    close = header_name_end( sp, c);

            if (close) {
                size_t  len = close - sp + 1;

                if (len + 1 > (size_t) (limit - tp))
                    cfatal( "Too long header name", NULL, 0L, NULL);
                *tp++ = c;
                memcpy( tp, sp, len);
                tp += len;
                header_end = tp;
                sp += len;
                continue;
            }
        }

        switch (c) {
        case '/':
            switch (*sp++) {
            case '*':                       /* Start of a comment   */
com_start:
                before_comment = logical_start_line;
                if ((sp = read_a_comment( sp, &com_size)) == NULL) {
                    free( temp);            /* End of file with un- */
                    return  NULL;           /*   terminated comment */
                }
                if (track_lines && before_comment != logical_start_line) {
                    input_line = logical_start_line;
                    edit = 0;
                }
                if (keep_spaces && xcpp_mode != OLD_PREP) {
                    if (tp + com_size >= limit - 1)     /* Too long comment */
                        com_size = limit - tp - 1;      /* Truncate */
                    while (com_size--)
                        *tp++ = ' ';        /* Spaces of the comment length */
                    break;
                }
                switch (xcpp_mode) {
                case POST_STD:
                    if (temp < tp && *(tp - 1) != ' ')
                        *tp++ = ' ';        /* Squeeze white spaces */
                    break;
                case OLD_PREP:
                    if (temp == tp
                            || ! (char_type[ *(tp - 1) & UCHARMAX] & HSP))
                        *tp++ = COM_SEP;    /* Convert to magic character   */
                    break;
                default:
                    if (temp == tp ||
                            ! (char_type[ *(tp - 1) & UCHARMAX] & HSP))
                        *tp++ = ' ';        /* Squeeze white spaces */
                    break;
                }
                break;
            case '/':                                       /* //   */
                if (! standard)
                    goto  not_comment;
                /* Comment when C++ or __STDC_VERSION__ >= 199901L      */
                /* Need not to convert to a space because '\n' follows  */
                if (! stdc2 && (warn_level & 2))
                    cwarn( "Parsed \"//\" as comment"       /* _W2_ */
                            , NULL, 0L, NULL);
                if (keep_comments) {
                    sp -= 2;
                    while (*sp != '\n')     /* Until end of line    */
                        xcpp_fputc( *sp++, OUT);
                    xcpp_fputc('\n', OUT);
                    wrong_line = TRUE;
                }
                goto  end_line;
            default:                        /* Not a comment        */
not_comment:
                *tp++ = '/';
                sp--;                       /* To re-read           */
                break;
            }
            break;
        case '\r':                          /* Vertical white spaces*/
                /* Note that [CR+LF] is already converted to [LF].  */
        case '\f':
        case '\v':
            if (warn_level & 4)
                cwarn( "Converted %.0s0x%02lx to a space"   /* _W4_ */
                    , NULL, (long) c, NULL);
        case '\t':                          /* Horizontal space     */
        case ' ':
            if (keep_spaces) {
                if (c == '\t')
                    *tp++ = '\t';
                else
                    *tp++ = ' ';            /* Convert to ' '       */
            } else if (! (char_type[ *(tp - 1) & UCHARMAX] & HSP)) {
                *tp++ = ' ';                /* Squeeze white spaces */
            } else if (xcpp_mode == OLD_PREP && *(tp - 1) == COM_SEP) {
                *(tp - 1) = ' ';    /* Replace COM_SEP with ' '     */
            }
            break;
        case '"':                           /* String literal       */
        case '\'':                          /* Character constant   */
            infile->bptr = sp;
            if (cplus11 && c == '"' && ! follows_number
                    && is_raw_prefix( temp, tp, mb_end)) {
                char *  start = tp;

                tp = scan_raw_string( tp, limit, TRUE); /* C++11    */
                if (track_lines && tp) {
                    /* Raw strings retain their physical newlines. */
                    while (start < tp)
                        if (*start++ == '\n')
                            input_line++;
                    while (edit < n_line_edits && line_edits[ edit].pos
                            < (size_t) (infile->bptr - infile->buffer))
                        edit++;
                }
            } else if (standard) {
                tp = scan_quote( c, tp, limit, TRUE);
            } else {
                in_string = TRUE;   /* Enable line splicing by scan_quote() */
                tp = scan_quote( c, tp, limit, TRUE);   /* (not by get_ch())*/
                in_string = FALSE;
            }
            if (tp == NULL) {
                free( temp);                /* Unbalanced quotation */
                return  parse_line();       /* Skip the line        */
            }
            if (raw_newlines) {
                /*
                 * A raw string literal spanned the lines.  A directive line
                 * or a skipped line outputs no <newline>, hence the line
                 * number should be synchronized afterwards.
                 */
                char *  lp = temp;

                while (char_type[ *lp & UCHARMAX] & HSP)
                    lp++;
                if (! compiling || *lp == '#' || (xcpp_mode == STD
                        && *lp == '%' && *(lp + 1) == ':')) {
                    wrong_line = TRUE;
                    raw_newlines = 0;
                }
            }
            sp = infile->bptr;
            break;
        default:
            if (iscntrl( c)) {
                cerror(             /* Skip the control character   */
    "Illegal control character %.0s0x%lx, skipped the character"    /* _E_  */
                        , NULL, (long) c, NULL);
            } else {                        /* Any valid character  */
                *tp++ = c;
            }
            break;
        }

        if (limit < tp) {
            *tp = EOS;
            cfatal( "Too long line spliced by comments"     /* _F_  */
                    , NULL, 0L, NULL);
        }
    }

end_line:
    if (temp < tp && (char_type[ *(tp - 1) & UCHARMAX] & HSP))
        tp--;                       /* Remove trailing white space  */
    *tp++ = '\n';
    *tp = EOS;
    if (track_lines) {
        parsed_file = infile;
        parsed_length = tp - temp - 1;
    }
    infile->bptr = strcpy( infile->buffer, temp);   /* Write back to buffer */
    free( temp);
    if (macro_line != 0 && macro_line != MACRO_ERROR) { /* Expanding macro  */
        temp = infile->buffer;
        while (char_type[ *temp & UCHARMAX] & HSP)
            temp++;
        if (*temp == '#'        /* This line starts with # token    */
                || (xcpp_mode == STD && *temp == '%' && *(temp + 1) == ':'))
            if (warn_level & 1)
                cwarn(
    "Macro started at line %.0s%ld swallowed directive-like line"   /* _W1_ */
                    , NULL, macro_line, NULL);
    }
    return  infile->buffer;
}

static char *   read_a_comment(
    char *      sp,                         /* Source               */
    size_t *    sizp                        /* Size of the comment  */
)
/*
 * Read over a comment (which may cross the lines).
 */
{
    int         c;
    char *      saved_sp;
    int         cat_line = 0;       /* Number of catenated lines    */

    if (keep_spaces) {
        saved_sp = sp - 2;          /* '-2' for beginning / and *   */
        *sizp = 0;
    }        
    if (keep_comments)                      /* If writing comments  */
        xcpp_fputs( "/*", OUT);             /* Write the initializer*/
    c = *sp++;

    while (1) {                             /* Eat a comment        */
        if (keep_comments)
            xcpp_fputc( c, OUT);

        switch (c) {
        case '/':
            if ((c = *sp++) != '*')         /* Don't let comments   */
                continue;                   /*   nest.              */
            if (warn_level & 1)
                cwarn( "\"/*\" within comment", NULL, 0L, NULL);    /* _W1_ */
            if (keep_comments)
                xcpp_fputc( c, OUT);
                                            /* Fall into * stuff    */
        case '*':
            if ((c = *sp++) != '/')         /* If comment doesn't   */
                continue;                   /*   end, look at next. */
            if (keep_comments) {            /* Put out comment      */
                xcpp_fputc( c, OUT);        /*   terminator, too.   */
                xcpp_fputc( '\n', OUT);     /* Append '\n' to avoid */
                    /*  trouble on some other tools such as rpcgen. */
                wrong_line = TRUE;
            }
            if (keep_spaces)                /* Save the length      */
                *sizp = *sizp + (sp - saved_sp);
            if ((xcpp_debug & MACRO_CALL) && compiling) {
                if (cat_line) {
                    cat_line++;
                    com_cat_line.len[ cat_line]         /* Catenated length */
                            = com_cat_line.len[ cat_line - 1]
                                + strlen( infile->buffer) - 1;
                                            /* '-1' for '\n'        */
                    com_cat_line.last_line = src_line;
                }
            }
            return  sp;                     /* End of comment       */
        case '\n':                          /* Line-crossing comment*/
            if (keep_spaces)                /* Save the length      */
                *sizp = *sizp + (sp - saved_sp) - 1;    /* '-1' for '\n'    */
            if ((xcpp_debug & MACRO_CALL) && compiling) {
                                    /* Save location informations   */
                if (cat_line == 0)  /* First line of catenation     */
                    com_cat_line.start_line = src_line;
                if (cat_line >= MAX_CAT_LINE - 1) {
                    *sizp = 0;      /* Discard the too long comment */
                    cat_line = 0;
                    if (warn_level & 4)
                        cwarn(
                        "Too long comment, discarded up to here"    /* _W4_ */
                                , NULL, 0L, NULL);
                }
                cat_line++;
                com_cat_line.len[ cat_line]
                        = com_cat_line.len[ cat_line - 1]
                            + strlen( infile->buffer) - 1;
            }
            if ((saved_sp = sp = get_line( TRUE)) == NULL)
                return  NULL;       /* End of file within comment   */
                /* Never happen, because at_eof() supplement closing*/
            wrong_line = TRUE;      /* We'll need a #line later     */
            break;
        default:                            /* Anything else is     */
            break;                          /*   just a character   */
        }                                   /* End switch           */

        c = *sp++;
    }                                       /* End comment loop     */

    return  sp;                             /* Never reach here     */
}

static char *   xcpp_fgets(
    char *  s,
    int     size,
    FILE *  stream,
    int *   crlf,
    int *   nul
)
/*
 * Read one physical line. In C++17, CR and CRLF both end a source line,
 * and a NUL byte is mapped to a space before tokenization.
 */
{
    char *  out = s;
    int     c;

    *crlf = *nul = FALSE;
    if (cplus_val < CPLUS17_VERSION || size < 2)
        return  fgets( s, size, stream);
    while (--size > 0 && (c = getc( stream)) != EOF) {
        if (c == 0) {
            *nul = TRUE;
            c = ' ';
        } else if (c == '\r') {
            c = getc( stream);
            if (c == '\n')
                *crlf = TRUE;
            else if (c != EOF)
                ungetc( c, stream);
            c = '\n';
        }
        *out++ = c;
        if (c == '\n')
            break;
    }
    *out = EOS;
    return  out == s ? NULL : s;
}

static char *   get_line(
    int     in_comment
)
/*
 * ANSI (ISO) C: translation phase 1, 2.
 * Get the next logical line from source file.
 * Convert [CR+LF] to [LF].
 */
{
    if (infile == NULL)                     /* End of a source file */
        return  NULL;
    infile->bptr = infile->buffer;
    logical_start_line = src_line + 1;
    n_line_edits = 0;                   /* Clear the record of conversions  */
    raw_newlines = 0;
    if ((xcpp_debug & MACRO_CALL) && src_line == 0) /* Initialize   */
        com_cat_line.last_line = bsl_cat_line.last_line = 0L;
    return  read_lines( infile->buffer, in_comment);
}

static char *   read_lines(
    char *  ptr,                /* Where to read into infile->buffer    */
    int     in_comment
)
/*
 * Read the physical lines from the source file into infile->buffer at 'ptr'
 * doing the translation phase 1 and 2, until a logical line is completed.
 * Return the logical line or NULL at end of file.
 *   While 'in_raw_string' is TRUE, i.e. while scan_raw_string() is reading
 * a raw string literal spanning the lines, return one physical line as it
 * is (at 'ptr') without conversion, or NULL at end of file.
 */
{
#if COMPILER == INDEPENDENT
#define cr_warn_level 1
#else
#define cr_warn_level 2
#endif
    static int  cr_converted;
    int     len;                            /* Line length - alpha  */
    int     cat_line = 0;           /* Number of catenated lines    */
    int     crlf, nul;

    while (xcpp_fgets( ptr, (int) (infile->buffer + NBUFF - ptr), infile->fp,
                &crlf, &nul) != NULL) {
        /* Translation phase 1  */
        src_line++;                 /* Gotten next physical line    */
        if (nul && (warn_level & 1))
            cwarn( "NUL byte in source mapped to a space", NULL, 0L, NULL);
        if (standard && src_line == std_limits.line_num + 1
                && (warn_level & 1))
            cwarn( "Line number %.0s\"%ld\" got beyond range"       /* _W1_ */
                    , NULL, src_line, NULL);
        if (xcpp_debug & (TOKEN | GETC)) {  /* Dump it to DBG       */
            xcpp_fprintf( DBG, "\n#line %ld (%s)", src_line, cur_fullname);
            dump_string( NULL, ptr);
        }
        len = strlen( ptr);
        if (NBUFF - 1 <= ptr - infile->buffer + len
                && *(ptr + len - 1) != '\n') {
                /* The line does not yet end, though the buffer is full.    */
            if (NBUFF - 1 <= len)
                cfatal( "Too long source line"              /* _F_  */
                        , NULL, 0L, NULL);
            else
                cfatal( "Too long logical line"             /* _F_  */
                        , NULL, 0L, NULL);
        }
        if (infile->first_line) {
            infile->first_line = FALSE;
            if (cplus_val >= CPLUS17_VERSION && (mbchar & UTF8) && len >= 3
                    && memcmp( ptr, "\357\273\277", 3) == 0) {
                len -= 3;
                memmove( ptr, ptr + 3, len + 1);
                if (len == 0)
                    break;
            }
        }
        if (*(ptr + len - 1) != '\n') { /* Unterminated source line */
            if (in_raw_string) {
                strcpy( ptr + len, "\n");   /* Supplement <newline> */
                return  ptr;
            }
            break;
        }
        if (len >= 2 && *(ptr + len - 2) == '\r') {         /* [CR+LF]      */
            *(ptr + len - 2) = '\n';
            *(ptr + --len) = EOS;
            crlf = TRUE;
        }
        if (crlf && ! cr_converted && (warn_level & cr_warn_level)) {
            cwarn( "Converted [CR+LF] to [LF]", NULL, 0L, NULL);
            cr_converted = TRUE;
        }
        if (in_raw_string)
            return  ptr;        /* A line in a raw string literal as it is  */
        if (standard && phase_1_2( ptr, &cat_line)) {
            ptr = infile->bptr;     /* Spliced; read the next line  */
            continue;
        }
        if ((xcpp_debug & MACRO_CALL) && compiling) {
            if (cat_line && cat_line < MAX_CAT_LINE) {
                bsl_cat_line.len[ ++cat_line] = strlen( infile->buffer) - 1;
                                /* Catenated length: '-1' for '\n'  */
                bsl_cat_line.last_line = src_line;
            }
        }
        return  infile->bptr = infile->buffer;      /* Logical line */
    }

    /* End of a (possibly included) source file */
    if (ferror( infile->fp))
        cfatal( "File read error", NULL, 0L, NULL);         /* _F_  */
    if (in_raw_string) {        /* End of file within a raw string literal  */
        *infile->buffer = EOS;      /* Discard the unterminated literal */
        infile->bptr = infile->buffer;
        raw_newlines = 0;
        return  NULL;
    }
    if ((ptr = at_eof( in_comment)) != NULL)        /* Check at end of file */
        return  ptr;                        /* Partial line supplemented    */
    raw_newlines = 0;
    if (option_flags.z) {
        no_output--;                        /* End of included file */
        keep_comments = option_flags.c && compiling && !no_output;
    }
    return  NULL;
}

static int  phase_1_2(
    char *  ptr,            /* The physical line in infile->buffer  */
    int *   cat_line        /* Number of catenated lines (for -K)   */
)
/*
 * Do the translation phase 1 and 2 on the physical line just read: convert
 * trigraphs (and digraphs in POST_STD mode) and delete <backslash><newline>.
 * If the line ends with <backslash><newline>, set infile->bptr to the
 * position of the deleted <backslash>, where the next physical line is to
 * be read, and return TRUE.  Else return FALSE.
 * Called only in Standard mode.
 */
{
    int     len;

    if (option_flags.trig) {
        recording_edits = TRUE;
        cnv_trigraph( ptr);
        recording_edits = FALSE;
    }
    if (xcpp_mode == POST_STD && option_flags.dig)
        cnv_digraph( ptr);
    len = strlen( ptr);
    /* Translation phase 2  */
    len -= 2;
    if (len >= 0 && *(ptr + len) == '\\' && ! last_is_mbchar( ptr, len)) {
                            /* <backslash><newline> (not MBCHAR)    */
        infile->bptr = ptr + len;           /* Splice the lines     */
        record_edit( (size_t) (infile->bptr - infile->buffer), EDIT_SPLICE
                , 0);
        wrong_line = TRUE;
        if ((xcpp_debug & MACRO_CALL) && compiling) {
                            /* Save location informations   */
            if (*cat_line == 0)             /* First line of catenation */
                bsl_cat_line.start_line = src_line;
            if (*cat_line < MAX_CAT_LINE)
                            /* Record the catenated length  */
                bsl_cat_line.len[ ++*cat_line] = strlen( infile->buffer) - 2;
            /* Else ignore  */
        }
        return  TRUE;
    }
#if NBUFF-2 > SLEN90MIN
    if (ptr - infile->buffer + len + 2 > std_limits.str_len + 1
            && (warn_level & 4))            /* +1 for '\n'          */
        cwarn( "Logical source line longer than %.0s%ld bytes"      /* _W4_ */
                , NULL, std_limits.str_len, NULL);
#endif
    return  FALSE;
}

static void record_edit(
    size_t  pos,                    /* Offset in infile->buffer     */
    int     kind,                   /* EDIT_SPLICE or EDIT_TRIGRAPH */
    int     ch                      /* The third char of trigraph   */
)
/*
 * Record a conversion of the translation phase 1 or 2 on the current
 * logical line so that scan_raw_string() can revert it.
 */
{
    LINE_EDIT * edit;

    if (kind == EDIT_SPLICE && n_line_edits > 0) {
        edit = &line_edits[ n_line_edits - 1];
        if (edit->kind == EDIT_TRIGRAPH && edit->pos == pos
                && edit->ch == '/') {
            /* The deleted <backslash> had been converted from "??/"  */
            edit->kind = EDIT_TRI_SPLICE;
            edit->next_line = src_line + 1;
            return;
        }
    }
    if (n_line_edits >= max_line_edits) {
        max_line_edits += 64;
        line_edits = (LINE_EDIT *) xrealloc( (char *) line_edits
                , max_line_edits * sizeof (LINE_EDIT));
    }
    edit = &line_edits[ n_line_edits++];
    edit->pos = pos;
    edit->kind = kind;
    edit->ch = ch;
    edit->next_line = kind == EDIT_SPLICE ? src_line + 1 : 0;
}

#define TRIOFFSET       10

int     cnv_trigraph(
    char *      in
)
/*
 * Perform in-place trigraph replacement on a physical line.  This was added
 * to the C90.  In an input text line, the sequence ??[something] is
 * transformed to a character (which might not appear on the input keyboard).
 */
{
    const char * const  tritext = "=(/)'<!>-\0#[\\]^{|}~";
    /*                             ^          ^
     *                             +----------+
     *                             this becomes this
     */
    int     count = 0;
    const char *    tp;

    while ((in = strchr( in, '?')) != NULL) {
        if (*++in != '?')
            continue;
        while (*++in == '?')
            ;
        if ((tp = strchr( tritext, *in)) == NULL)
            continue;
        *(in - 2) = *(tp + TRIOFFSET);
        in--;
        memmove( in, in + 2, strlen( in + 1));
        if (recording_edits)        /* For raw string literal of C++11  */
            record_edit( (size_t) ((in - 1) - infile->buffer), EDIT_TRIGRAPH
                    , *tp);
        count++;
    }

    if (count && (warn_level & 16))
        cwarn( "%.0s%ld trigraph(s) converted"          /* _W16_    */
                , NULL, (long) count, NULL);
    return  count;
}

int     cnv_digraph(
    char *      in
)
/*
 * Perform in-place digraph replacement on a physical line.
 * Called only in POST_STD mode.
 */
{
    int     count = 0;
    int     i;
    int     c1, c2;

    while ((i = strcspn( in, "%:<")), (c1 = *(in + i)) != '\0') {
        in += i + 1;
        c2 = *in;
        switch (c1) {
        case '%'    :
            switch (c2) {
            case ':'    :   *(in - 1) = '#';    break;
            case '>'    :   *(in - 1) = '}';    break;
            default     :   continue;
            }
            break;
        case ':'    :
            switch (c2) {
            case '>'    :   *(in - 1) = ']';    break;
            default     :   continue;
            }
            break;
        case '<'    :
            switch (c2) {
            case '%'    :   *(in - 1) = '{';    break;
            case ':'    :
                if (cplus11 && *(in + 1) == ':' && *(in + 2) != ':'
                        && *(in + 2) != '>')
                    continue;   /* C++11: "<::" is not "<:" ":"    */
                *(in - 1) = '[';
                break;
            default     :   continue;
            }
            break;
        }
        memmove( in, in + 1, strlen( in));
        count++;
    }

    if (count && (warn_level & 16))
        cwarn( "%.0s%ld digraph(s) converted"           /* _W16_    */
                , NULL, (long) count, NULL);
    return  count;
}

static char *   at_eof(
    int     in_comment
)
/*
 * Check the partial line, unterminated comment, unbalanced #if block,
 * uncompleted macro call at end of a file or at end of input.
 * Supplement the line terminator, if possible.
 * Return the supplemented line or NULL on unrecoverable error.
 */
{
    const char * const  format
            = "End of %s with %.0ld%s";                 /* _E_ _W1_ */
    const char * const  unterm_if_format
= "End of %s within #if (#ifdef) section started at line %ld";  /* _E_ _W1_ */
    const char * const  unterm_macro_format
            = "End of %s within macro call started at line %ld";/* _E_ _W1_ */
    const char * const  input
            = infile->parent ? "file" : "input";        /* _E_ _W1_ */
    const char * const  no_newline
            = "no newline, supplemented newline";       /* _W1_     */
    const char * const  unterm_com
            = "unterminated comment, terminated the comment";   /* _W1_     */
    const char * const  backsl = "\\, deleted the \\";  /* _W1_     */
    const char * const  unterm_asm_format
= "End of %s with unterminated #asm block started at line %ld"; /* _E_ _W1_ */
    size_t  len;
    char *  cp;

    cp = infile->buffer;
    len = strlen( cp);
    if (len && *(cp += (len - 1)) != '\n') {
        *++cp = '\n';                       /* Supplement <newline> */
        *++cp = EOS;
        /* C++11 defines the behavior, so the warning is suppressed */
        if (xcpp_mode != OLD_PREP && ! cplus11 && (warn_level & 1))
            cwarn( format, input, 0L, no_newline);
        return  infile->bptr = infile->buffer;
    }
    if (standard && infile->buffer < infile->bptr) {
                            /* No line after <backslash><newline>   */
        cp = infile->bptr;
        *cp++ = '\n';                       /* Delete the \\        */
        *cp = EOS;
        if (warn_level & 1)
            cwarn( format, input, 0L, backsl);
        return  infile->bptr = infile->buffer;
    }
    if (in_comment) {               /* End of file within a comment */
        if (cplus_val >= CPLUS17_VERSION)
            cerror( format, input, 0L, unterm_com);
        else if (xcpp_mode != OLD_PREP && (warn_level & 1))
            cwarn( format, input, 0L, unterm_com);
        /* The partial comment line has been already read by        */
        /* read_a_comment(), so supplement the  next line.          */
        strcpy( infile->buffer, "*/\n");
        return  infile->bptr = infile->buffer;
    }

    if (infile->initif < ifptr) {
        IFINFO *    ifp = infile->initif + 1;
        if (standard) {
            cerror( unterm_if_format, input, ifp->ifline, NULL);
            ifptr = infile->initif;         /* Clear information of */
            compiling = ifptr->stat;        /*   erroneous grouping */
        } else if (xcpp_mode == KR && (warn_level & 1)) {
            cwarn( unterm_if_format, input, ifp->ifline, NULL);
        }
    }

    if (macro_line != 0 && macro_line != MACRO_ERROR
            && ((xcpp_mode == STD && in_getarg) || ! standard)) {
        if (standard) {
            cerror( unterm_macro_format, input, macro_line, NULL);
            macro_line = MACRO_ERROR;
        } else if (warn_level & 1) {
            cwarn( unterm_macro_format, input, macro_line, NULL);
        }
    }

    if (in_asm && xcpp_mode == KR && (warn_level & 1))
        cwarn( unterm_asm_format, input, in_asm, NULL);

    return  NULL;
}

void    unget_ch( void)
/*
 * Back the pointer to reread the last character.  Fatal error (code bug)
 * if we back too far.  unget_ch() may be called, without problems, at end of
 * file.  Only one character may be ungotten.  If you need to unget more,
 * call unget_string().
 */
{
    if (in_token) {
        infile->bptr--;
        return;
    }

    if (infile != NULL) {
        if (xcpp_mode == POST_STD && infile->fp) {
            switch (insert_sep) {
            case INSERTED_SEP:  /* Have just read an inserted separator */
                insert_sep = INSERT_SEP;
                return;
            case INSERT_SEP:
                cfatal( "Bug: unget_ch() just after scan_token()"   /* _F_  */
                        , NULL, 0L, NULL);
                break;
            default:
                break;
            }
        }
        --infile->bptr;
        if (infile->bptr < infile->buffer)      /* Shouldn't happen */
            cfatal( "Bug: Too much pushback", NULL, 0L, NULL);      /* _F_  */
    }

    if (xcpp_debug & GETC)
        dump_unget( "after unget");
}

FILEINFO *  unget_string(
    const char *    text,               /* Text to unget            */
    const char *    name                /* Name of the macro, if any*/
)
/*
 * Push a string back on the input stream.  This is done by treating
 * the text as if it were a macro or a file.
 */
{
    FILEINFO *      file;
    size_t          size;

    if (text)
        size = strlen( text) + 1;
    else
        size = 1;
    file = get_file( name, NULL, NULL, size, FALSE);
    if (text)
        memcpy( file->buffer, text, size);
    else
        *file->buffer = EOS;
    return  file;
}

char *  save_string(
    const char *      text
)
/*
 * Store a string into free memory.
 */
{
    char *      result;
    size_t      size;

    size = strlen( text) + 1;
    result = xmalloc( size);
    memcpy( result, text, size);
    return  result;
}

char *  quote_filename( const char * name, int spelled)
/*
 * Return a string literal for a source path or the spelling from #line.
 */
{
    char *  quoted = xmalloc( strlen( name) * 4 + 3);
    char *  out = quoted;

    *out++ = '"';
    if (spelled) {
        out = stpcpy( out, name);
    } else {
        while (*name) {
            int     c = *name++ & UCHARMAX;

#if MBCHAR
            if (char_type[ c] & mbchk) {
                char *  rest = (char *) name;

                *out++ = c;
                mb_read( c, &rest, &out);
                name = rest;
                continue;
            }
#endif
            if (c == '\\' || c == '"') {
                *out++ = '\\';
                *out++ = c;
            } else if (iscntrl( c)) {
                out += sprintf( out, "\\%03o", (unsigned) c);
            } else {
                *out++ = c;
            }
        }
    }
    *out++ = '"';
    *out = EOS;
    return  quoted;
}

FILEINFO *  get_file(
    const char *    name,                   /* File or macro name   */
    const char *    src_dir,                /* Source file directory*/
    const char *    fullname,               /* Full path list       */
    size_t      bufsize,                    /* Line buffer size     */
    int         include_opt         /* Specified by -include opt (for GCC)  */
)
/*
 * Common FILEINFO buffer initialization for a new file or macro.
 */
{
    FILEINFO *  file;

    file = (FILEINFO *) xmalloc( sizeof (FILEINFO));
    file->buffer = xmalloc( bufsize);
    file->bptr = file->buffer;              /* Initialize line ptr  */
    file->buffer[ 0] = EOS;                 /* Force first read     */
    file->first_line = TRUE;
    file->utf8_path = FALSE;
    file->filename_spelled = FALSE;
    file->line = 0L;                        /* (Not used just yet)  */
    file->fp = NULL;                        /* No file yet          */
    file->pos = 0L;                         /* No pos to remember   */
    file->parent = infile;                  /* Chain files together */
    file->initif = ifptr;                   /* Initial ifstack      */
    file->include_opt = include_opt;        /* Specified by -include*/
    file->dirp = NULL;                      /* No include dir yet   */
    file->real_fname = name;                /* Save file/macro name */
    file->full_fname = fullname;            /* Full path list       */
    if (name) {
        file->filename = xmalloc( strlen( name) + 1);
        strcpy( file->filename, name);      /* Copy for #line       */
    } else {
        file->filename = NULL;
    }
    if (src_dir) {
        file->src_dir = xmalloc( strlen( src_dir) + 1);
        strcpy( file->src_dir, src_dir);
    } else {
        file->src_dir = NULL;
    }
#if XCPP_LIB
    file->last_fputc = xcpp_lib_fputc;
    file->last_fputs = xcpp_lib_fputs;
    file->last_fprintf = xcpp_lib_fprintf;
#endif
    if (infile != NULL) {                   /* If #include file     */
        infile->line = src_line;            /* Save current line    */
#if XCPP_LIB
        infile->last_fputc = xcpp_fputc;
        infile->last_fputs = xcpp_fputs;
        infile->last_fprintf = xcpp_fprintf;
#endif
    }
    infile = file;                          /* New current file     */

    return  file;                           /* All done.            */
}

static const char * const   out_of_memory
    = "Out of memory (required size is %.0s0x%lx bytes)";   /* _F_  */

char *
(xmalloc)(
    size_t      size
)
/*
 * Get a block of free memory.
 */
{
    char *      result;

    if ((result = (char *) malloc( size)) == NULL) {
        if (xcpp_debug & MEMORY)
            print_heap();
       cfatal( out_of_memory, NULL, (long) size, NULL);
    }
    return  result;
}

char *  (xrealloc)(
    char *      ptr,
    size_t      size
)
/*
 * Reallocate malloc()ed memory.
 */
{
    char *      result;

    if ((result = (char *) realloc( ptr, size)) == NULL && size != 0) {
        /* 'size != 0' is necessary to cope with some               */
        /*   implementation of realloc( ptr, 0) which returns NULL. */
        if (xcpp_debug & MEMORY)
            print_heap();
        cfatal( out_of_memory, NULL, (long) size, NULL);
    }
    return  result;
}

LINE_COL *  get_src_location(
    LINE_COL *  p_line_col          /* Line and column on phase 4   */
)
/*
 * Convert line-column datum of just after translation phase 3 into that of
 * phase 2, tracing back line splicing by a comment and <backslash><newline>.
 * Note: This conversion does not give correct datum on a line catenated by
 * both of <backslash><newline> and line-crossing-comment at the same time.
 *
 * com_cat_line and bsl_cat_line have data only on last catenated line.
 * com_cat_line.len[] and bsl_cat_line.len[] have the length of catenated
 * line, and len[ 0] is always 0, followed by len[ 1], len[ 2], ..., as
 * accumulated length of successively catenated lines.
 */
{
    long        line;
    size_t      col;
    size_t *    cols;
    CAT_LINE *  l_col_p;
    int         i;

    line = p_line_col->line;
    col = p_line_col->col;

    for (i = 0; i <= 1; i++) {
        l_col_p = i ? & bsl_cat_line : & com_cat_line;
        if (l_col_p->last_line != line)
            continue;
        /* Else just catenated line */
        cols = l_col_p->len + 1;
        while (*cols < col)
            cols++;
        if (col <= *cols) {
            cols--;
            col -= *cols;
        }
        line = l_col_p->start_line + (cols - l_col_p->len);
    }

    p_line_col->line = line;
    p_line_col->col = col + 1;
                    /* col internally start at 0, output start at 1 */

    return  p_line_col;
}

static void put_line(
    char *  out,
    FILE *  fp
)
/*
 * Put out a logical source line.
 * This routine is called only in OLD_PREP mode.
 */
{
    int     c;

    while ((c = *out++) != EOS) {
        if (c != COM_SEP)           /* Skip 0-length comment        */
            xcpp_fputc( c, FP2DEST( fp));
    }
}

static void do_msg(
    const char *    severity,       /* "fatal", "error", "warning"  */
    const char *    format,         /* Format for the error message */
    const char *    arg1,           /* String arg. for the message  */
    long            arg2,           /* Integer argument             */
    const char *    arg3            /* Second string argument       */
)
/*
 * Print filenames, macro names, line numbers and error messages.
 * Also print macro definitions on macro expansion problems.
 */
{
    FILEINFO *  file;
    DEFBUF *    defp;
    int         i;
    size_t      slen;
    const char *    arg_s[ 2];
    char *      arg_t[ 2];
    char *      tp;
    const char *    sp;
    int         c;
    int         ind;

    fflush( fp_out);                /* Synchronize output and diagnostics   */
    arg_s[ 0] = arg1;  arg_s[ 1] = arg3;

    for (i = 0; i < 2; i++) {   /* Convert special characters to visible    */
        sp = arg_s[ i];
        if (sp != NULL)
            slen = strlen( sp) + 1;
        else
            slen = 1;
        tp = arg_t[ i] = (char *) malloc( slen);
            /* Don't use xmalloc() so as not to cause infinite recursion    */
        if (sp == NULL || *sp == EOS) {
            *tp = EOS;
            continue;
        }

        while ((c = *sp++) != EOS) {
            switch (c) {
            case TOK_SEP:
                if (xcpp_mode == OLD_PREP)      /* COM_SEP          */
                    break;              /* Skip magic characters    */
                /* Else fall through    */
            case RT_END:
            case CAT_D:
            case CAT:
            case ST_QUOTE_D:
            case ST_QUOTE:
            case DEF_MAGIC:
                if (! standard)
                    *tp++ = ' ';
                break;                  /* Skip the magic characters*/
            case IN_SRC:
                if (! standard)
                    *tp++ = ' ';
                if (SOURCE_TOKEN_INDEXED)
                    sp += 2;            /* Skip two more bytes      */
                break;
            case MAC_INF:
                if (xcpp_mode != STD) {
                    *tp++ = ' ';
                    /* Illegal control character, convert to a space*/
                } else {
                    switch (*sp++) {    /* Skip the magic characters*/
                    case MAC_ARG_START  :
                        sp++;
                        /* Fall through */
                    case MAC_CALL_START :
                        sp += 2;
                        break;
                    case MAC_ARG_END    :
                        if (! option_flags.v)
                            break;
                        else
                            sp++;
                            /* Fall through */
                    case MAC_CALL_END   :
                        if (option_flags.v)
                            sp += 2;
                        break;
                    }
                }
                break;
            case '\n':
                *tp++ = ' ';            /* Convert '\n' to a space  */
                break;
            default:
                *tp++ = c;
                break;
            }
        }

        if (*(sp - 2) == '\n')
            tp--;
        *tp = EOS;
    }

    /* Print source location and diagnostic */
    file = infile;
    while (file != NULL && (file->fp == NULL || file->fp == (FILE *)-1))
        file = file->parent;                        /* Skip macro   */
    if (file != NULL) {
        file->line = src_line;
        xcpp_fprintf( ERR, "%s:%ld: %s: ", cur_fullname, src_line, severity);
    }
    xcpp_fprintf( ERR, format, arg_t[ 0], arg2, arg_t[ 1]);
    xcpp_fputc( '\n', ERR);
    if (option_flags.no_source_line)
        goto  free_arg;

    /* Print source line, includers and expanding macros    */
    file = infile;
    if (file != NULL && file->fp != NULL) {
        if (xcpp_mode == OLD_PREP) {
            xcpp_fputs( "    ", ERR);
            put_line( file->buffer, fp_err);
        } else {
            xcpp_fprintf( ERR, "    %s", file->buffer);
                                            /* Current source line  */
        }
        file = file->parent;
    }
    while (file != NULL) {                  /* Print #includes, too */
        if (file->fp == NULL) {             /* Macro                */
            if (file->filename) {
                defp = look_id( file->filename);
                if ((defp->nargs > DEF_NOARGS_STANDARD)
                    && ! (file->parent && file->parent->filename
                        && str_eq( file->filename, file->parent->filename)))
                        /* If the name is not duplicate of parent   */
                    dump_a_def( "    macro", defp, FALSE, TRUE, fp_err);
            }
        } else {                            /* Source file          */
            if (file->buffer[ 0] == '\0')
                strcpy( file->buffer, "\n");
            if (xcpp_mode != OLD_PREP) {
                xcpp_fprintf( ERR, "    from %s: %ld:    %s",
                    file->line ? file->full_fname       /* Full-path-list   */
                        : "<stdin>",        /* Included by -include */
                    file->line,             /* Current line number  */
                    file->buffer);          /* The source line      */
            } else {
                xcpp_fprintf( ERR, "    from %s: %ld:    ", file->full_fname
                        , file->line);
                put_line( file->buffer, fp_err);
            }
        }
        file = file->parent;
    }

    if (! macro_name)
        goto  free_arg;
    /* Additional information of macro definitions  */
    expanding_macro[ 0].name = macro_name;
    for (ind = 0; ind <= exp_mac_ind; ind++) {
        int         ind_done;

        for (ind_done = 0; ind_done < ind; ind_done++)
            if (str_eq( expanding_macro[ ind].name
                    , expanding_macro[ ind_done].name))
                break;                      /* Already reported     */
        if (ind_done < ind)
            continue;
        for (file = infile; file; file = file->parent)
            if (file->fp == NULL && file->filename
                    && str_eq( expanding_macro[ ind].name, file->filename))
                break;                      /* Already reported     */
        if (file)
            continue;
        if ((defp = look_id( expanding_macro[ ind].name)) != NULL) {
            if (defp->nargs <= DEF_NOARGS_STANDARD)
                continue;                   /* Standard predefined  */
            dump_a_def( "    macro", defp, FALSE, TRUE, fp_err);
            /* Macro already read over  */
        }
    }

free_arg:
    for (i = 0; i < 2; i++)
        free( arg_t[ i]);
}

void    cfatal(
    const char *    format,
    const char *    arg1,
    long    arg2,
    const char *    arg3
)
/*
 * A real disaster.
 */
{
    do_msg( "fatal error", format, arg1, arg2, arg3);
    longjmp( error_exit, -1);
}

void    cerror(
    const char *    format,
    const char *    arg1,
    long    arg2,
    const char *    arg3
)
/*
 * Print a error message.
 */
{
    do_msg( "error", format, arg1, arg2, arg3);
    errors++;
}

void    cwarn(
    const char *    format,
    const char *    arg1,
    long    arg2,
    const char *    arg3
)
/*
 * Maybe an error.
 */
{
    do_msg( "warning", format, arg1, arg2, arg3);
}

void    dump_string(
    const char *    why,
    const char *    text
)
/*
 * Dump text readably.
 * Bug: macro argument number may be putout as a control character or any
 * other character, just after MAC_PARM has been read away.
 */
{
    const char *    cp;
    const char *    chr;
    int     c, c1, c2;

    if (why != NULL)
        xcpp_fprintf( DBG, " (%s)", why);
    xcpp_fputs( " => ", DBG);

    if (text == NULL) {
        xcpp_fputs( "NULL", DBG);
        return;
    }

    for (cp = text; (c = *cp++ & UCHARMAX) != EOS; ) {
        chr = NULL;

        switch (c) {
        case MAC_PARM_256:
        case MAC_PARM:
            c = c == MAC_PARM_256 ? 256 : *cp++ & UCHARMAX;
            xcpp_fprintf( DBG, "<%d>", c);
            break;
        case MAC_INF:
            if (! (xcpp_mode == STD && (xcpp_debug & MACRO_CALL)))
                goto  no_magic;
            /* Macro informations inserted by -K option */
            c2 = *cp++ & UCHARMAX;
            if (option_flags.v || c2 == MAC_CALL_START
                    || c2 == MAC_ARG_START) {
                c = ((*cp++ & UCHARMAX) - 1) * UCHARMAX;
                c += (*cp++ & UCHARMAX) - 1;
            }
            switch (c2) {
            case MAC_CALL_START:
                xcpp_fprintf( DBG, "<MAC%d>", c);
                break;
            case MAC_CALL_END:
                if (option_flags.v)
                    xcpp_fprintf( DBG, "<MAC_END%d>", c);
                else
                    chr = "<MAC_END>";
                break;
            case MAC_ARG_START:
                c1 = *cp++ & UCHARMAX;
                xcpp_fprintf( DBG, "<MAC%d:ARG%d>", c, c1 - 1);
                break;
            case MAC_ARG_END:
                if (option_flags.v) {
                    c1 = *cp++ & UCHARMAX;
                    xcpp_fprintf( DBG, "<ARG_END%d-%d>", c, c1 - 1);
                } else {
                    chr = "<ARG_END>";
                }
                break;
            }
            break;
        case DEF_MAGIC:
            if (standard) {
                chr = "<MAGIC>";
                break;
            }       /* Else fall through    */
        case CAT_D:
        case CAT:
            if (standard) {
                chr = c == CAT_D ? "%:%:" : "##";
                break;
            }       /* Else fall through    */
        case ST_QUOTE_D:
        case ST_QUOTE:
            if (standard) {
                chr = c == ST_QUOTE_D ? "%:" : "#";
                break;
            }       /* Else fall through    */
        case RT_END:
            if (standard) {
                chr = "<RT_END>";
                break;
            }       /* Else fall through    */
        case IN_SRC:
            if (standard) {
                if (SOURCE_TOKEN_INDEXED) {
                    int     num;
                    num = ((*cp++ & UCHARMAX) - 1) * UCHARMAX;
                    num += (*cp++ & UCHARMAX) - 1;
                    xcpp_fprintf( DBG, "<SRC%d>", num);
                } else {
                    chr = "<SRC>";
                }
            } else {                        /* Control character    */
                xcpp_fprintf( DBG, "<^%c>", c + '@');
            }
            break;
        case TOK_SEP:
            if (xcpp_mode == STD) {
                chr = "<TSEP>";
                break;
            } else if (xcpp_mode == OLD_PREP) {     /* COM_SEP      */
                chr = "<CSEP>";
                break;
            }       /* Else fall through    */
        default:
no_magic:
            if (c < ' ')
                xcpp_fprintf( DBG, "<^%c>", c + '@');
            else
                xcpp_fputc( c, DBG);
            break;
        }

        if (chr)
            xcpp_fputs( chr, DBG);
    }

    xcpp_fputc( '\n', DBG);
}

void    dump_unget(
    const char *    why
)
/*
 * Dump all ungotten junk (pending macros and current input lines).
 */
{
    const FILEINFO *    file;

    xcpp_fputs( "dump of pending input text", DBG);
    if (why != NULL) {
        xcpp_fputs( "-- ", DBG);
        xcpp_fputs( why, DBG);
    }
    xcpp_fputc( '\n', DBG);

    for (file = infile; file != NULL; file = file->parent)
        dump_string( file->real_fname ? file->real_fname
                : file->filename ? file->filename : "NULL", file->bptr);
}

static void dump_token(
    int     token_type,
    const char *    cp                              /* Token        */
)
/*
 * Dump a token.
 */
{
    static const char * const   t_type[]
            = { "NAM", "NUM", "STR", "WSTR", "CHR", "WCHR", "OPE", "SPE"
            , "SEP", };

    xcpp_fputs( "token", DBG);
    dump_string( t_type[ token_type - NAM], cp);
}

