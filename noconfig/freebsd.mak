# makefile to compile XCPP version 2.7.2 for FreeBSD / GCC / UCB make
#       2008/11 kmatsui
#
# First, you must edit GCCDIR, BINDIR, INCDIR, gcc_maj_ver and gcc_min_ver.
# To make compiler-independent-build of XCPP do:
#       make
#       make install
# To make GCC-specific-build of XCPP do:
#       make COMPILER=GNUC
#       make COMPILER=GNUC install
# To re-compile XCPP using GCC-specific-build of XCPP do:
#       make COMPILER=GNUC PREPROCESSED=1
#       make COMPILER=GNUC PREPROCESSED=1 install
# To link malloc() package of kmatsui do:
#       make [COMPILER=GNUC] [PREPROCESSED=1] MALLOC=KMMALLOC
#       make [COMPILER=GNUC] [PREPROCESSED=1] MALLOC=KMMALLOC install
# To make libxcpp (subroutine build of xcpp):
#       make XCPP_LIB=1 xcpplib
#       make XCPP_LIB=1 xcpplib_install
# To make testmain using libxcpp:
#       make [OUT2MEM=1] testmain
#       make [OUT2MEM=1] testmain_install
# It usually needs root privilege to do 'make *install'.

# COMPILER:
#   Specify whether make a compiler-independent-build or GCC-specific-build
# compiler-independent-build:   empty
# compiler-specific-build:      GNUC

# NAME: name of xcpp executable
NAME ?= xcpp
CC = gcc
CXX = g++
CFLAGS = -c -O2 -Wall   # -ggdb -v
# for gcc 4.1 or later (Don't use this option to compile libxcpp)
#CFLAGS += -fstack-protector
CPPFLAGS =
#CPPFLAGS = -Wp,-v,-Q,-W3
    # for XCPP to output a bit verbose diagnosis to "xcpp.err"

LINKFLAGS = -o $(NAME)
# for gcc 4.1 or later (Don't use this option to compile libxcpp)
#LINKFLAGS += -fstack-protector

.if     empty(COMPILER)
# compiler-independent-build
CPPOPTS =
# BINDIR:   directory to install xcpp: /usr/bin or /usr/local/bin
BINDIR = /usr/local/bin
# INCDIR:   directory to install xcpp_lib.h, xcpp_out.h for libxcpp
INCDIR = /usr/local/include

.else
# compiler-specific-build:  Adjust for your system

.if     ! empty(COMPILER) && $(COMPILER) == GNUC
# The directory 'gcc' (cc) command is located (/usr/bin or /usr/local/bin)
GCCDIR ?= /usr/bin
# Set GCC version
gcc_maj_ver = 3
gcc_min_ver = 4
# INCDIR:   the compiler's version specific include directory, if it exists,
#       /usr/local/include or /usr/include, if it does not exist
INCDIR = /usr/local/include
#INCDIR ?= /usr/local/gcc-4.1.1/lib/gcc-lib/i386-unknown-freebsd6.3/4.1.1/include
CPPOPTS = -DCOMPILER=$(COMPILER) -DINC_DIR=\"$(INCDIR)\"

# BINDIR:   the directory where cpp0 or cc1 resides
BINDIR ?= /usr/libexec
#BINDIR ?= /usr/local/gcc-4.1.1/lib/gcc-lib/i386-unknown-freebsd6.3/4.1.1
cpu = i386
#cpu = x86_64
#cpu = ppc
#cpu = ppc64
.if $(gcc_maj_ver) == 2
cpp_call = $(BINDIR)/cpp0
.else
cpp_call = $(BINDIR)/cc1
.endif
.endif
.endif

MALLOC =
.if     !empty(MALLOC)
.if     $(MALLOC) == KMMALLOC
    LINKFLAGS += -L/usr/local/lib -lkmmalloc_debug
    MEM_MACRO = -D_MEM_DEBUG -DXMALLOC -I/usr/local/include
.endif
    MEM_MACRO += -D$(MALLOC)
.else
    MEM_MACRO =
.endif

OBJS = main.o directive.o eval.o expand.o support.o system.o mbchar.o

all :   $(NAME)
$(NAME) : $(OBJS)
	$(CC) $(OBJS) $(LINKFLAGS)

PREPROCESSED ?= 0

.if $(PREPROCESSED) == 1
CMACRO = -DPREPROCESSED
# Make a "pre-preprocessed" header file to recompile XCPP with XCPP.
xcpp.H	: system.H noconfig.H internal.H
.if ! empty(COMPILER) && $(COMPILER) == GNUC
	$(CC) -E -Wp,-b $(CPPFLAGS) $(CPPOPTS) $(MEM_MACRO) -o xcpp.H preproc.c
.else
	@echo "Do 'sudo make COMPILER=GNUC install' prior to recompile."
	@echo "Then, do 'make COMPILER=GNUC PREPROCESSED=1'."
	@exit
.endif
$(OBJS) : xcpp.H
.else
CMACRO = $(MEM_MACRO) $(CPPOPTS)
$(OBJS) : noconfig.H
main.o directive.o eval.o expand.o support.o system.o mbchar.o:   \
        system.H internal.H
.endif

.c.o    :
	$(CC) $(CFLAGS) $(CMACRO) $(CPPFLAGS) $<

install :
	install -s $(NAME) $(BINDIR)/$(NAME)
.if ! empty(COMPILER) && $(COMPILER) == GNUC
	@./set_xcpp.sh '$(GCCDIR)' '$(gcc_maj_ver)' '$(gcc_min_ver)'    \
            '$(cpp_call)' '$(CC)' '$(CXX)' 'x$(CPPFLAGS)' 'x' 'ln -s'  \
            '$(INCDIR)' SYS_FREEBSD $(cpu)
.endif

clean	:
	-rm *.o *.so $(NAME) xcpp.H xcpp.err libxcpp.*

uninstall:
	rm -f $(BINDIR)/$(NAME)
.if ! empty(COMPILER) && $(COMPILER) == GNUC
	@./unset_xcpp.sh '$(GCCDIR)' '$(gcc_maj_ver)' '$(gcc_min_ver)'   \
            '$(cpp_call)' '$(CC)' '$(CXX)' 'x' 'ln -s' '$(INCDIR)' SYS_FREEBSD
.endif

.if empty(COMPILER)
.if ! empty(XCPP_LIB) && $(XCPP_LIB) == 1
# compiler-independent-build and XCPP_LIB is specified:
CFLAGS += -DXCPP_LIB
LIBDIR = /usr/local/lib

xcpplib :   xcpplib_a xcpplib_so

xcpplib_a:  $(OBJS)
	ar -rv libxcpp.a $(OBJS)

# shared library
# xcpp 2.6.*: 0, xcpp 2.7: 1, xcpp 2.7.1: 2, xcpp 2.7.2: 3
CUR = 3
# xcpp 2.6.3: 0, xcpp 2.6.4: 1, xcpp 2.7, 2.7.1, 2.7.2: 0
REV = 0
# xcpp 2.6.*: 0, xcpp 2.7: 1, xcpp 2.7.1: 2, xcpp 2.7.2: 3
AGE = 3
SHLIB_VER = 0.$(CUR).$(REV)
SOBJS = main.so directive.so eval.so expand.so support.so system.so mbchar.so
.SUFFIXES: .so
.c.so   :
	$(CC) $(CFLAGS) $(MEM_MACRO) -c -fpic -o $*.so $*.c
xcpplib_so: $(SOBJS)
	$(CC) -shared -o libxcpp.so.$(SHLIB_VER) $(SOBJS)   # -fstack-protector
	chmod a+x libxcpp.so.$(SHLIB_VER)

xcpplib_install:
	cp libxcpp.a libxcpp.so.$(SHLIB_VER) $(LIBDIR)
	ranlib $(LIBDIR)/libxcpp.a
	ln -sf libxcpp.so.$(SHLIB_VER) $(LIBDIR)/libxcpp.so
	ln -sf libxcpp.so.$(SHLIB_VER) $(LIBDIR)/libxcpp.so.$(CUR)
	# You should do 'ldconfig' as a root after install.
	cp xcpp_lib.h xcpp_out.h $(INCDIR)
	$(CC) -o $(NAME) main_libxcpp.c -l $(NAME)
	install -s $(NAME) $(BINDIR)

xcpplib_uninstall:
	rm -f $(LIBDIR)/libxcpp.a $(LIBDIR)/libxcpp.so.$(SHLIB_VER) $(LIBDIR)/libxcpp.so.$(CUR) $(LIBDIR)/libxcpp.so
	rm -f $(BINDIR)/$(NAME)
	rm -f $(INCDIR)/xcpp*
.endif

# use xcpp as a subroutine from testmain.c
.if ! empty(OUT2MEM) && $(OUT2MEM) == 1
# output to memory buffer
CFLAGS += -DOUT2MEM
.endif
TMAIN_LINKFLAGS = testmain.o -o testmain -L /usr/local/lib -l $(NAME)
.if ! empty(MALLOC) && $(MALLOC) == KMMALLOC
    TMAIN_LINKFLAGS += -l kmmalloc_debug
.endif
testmain :   testmain.o
	$(CC) $(TMAIN_LINKFLAGS)
testmain_install :
	install -s testmain $(BINDIR)/testmain
testmain_uninstall   :
	rm -f $(BINDIR)/testmain
.endif

