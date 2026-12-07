# makefile to compile XCPP version 2.7.2 and later for MinGW / GCC / GNU make
#   2008/09   kmatsui
#
# First, you must edit GCCDIR, BINDIR, INCDIR, gcc_maj_ver and gcc_min_ver.
# To make compiler-independent-build of XCPP do:
#       make 
#       make install
# To make GCC-specific-build of XCPP:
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
# To make testmain using libxcpp (add 'DLL_IMPORT=1' to link against DLL):
#       make [OUT2MEM=1] testmain
#       make [OUT2MEM=1] testmain_install

# COMPILER:
#   Specify whether make a compiler-independent-build or GCC-specific-build
# compiler-independent-build:   empty
# compiler-specific-build:      GNUC

# NAME: name of xcpp executable
NAME = xcpp

# CC:   name of gcc executable
#       e.g. gcc, mingw32-gcc
CC = gcc
CXX = g++
CFLAGS = -c -O2 -Wall   #-v 
CPPFLAGS =

LINKFLAGS = -o $(NAME)

ifeq    ($(COMPILER), )
# compiler-independent-build
CPPOPTS =
# BINDIR:   directory to install xcpp: /usr/bin or /usr/local/bin
BINDIR = /usr/local/bin
# INCDIR:   directory to install xcpp_lib.h, xcpp_out.h for libxcpp
INCDIR = /usr/local/include

else
# compiler-specific-build:  Adjust for your system

ifeq    ($(COMPILER), GNUC)
# The directory where 'gcc' (cc) command is located
GCCDIR = /mingw/bin
# set GCC version
gcc_maj_ver = 3
gcc_min_ver = 4
# INCDIR:   version specific include directory
INCDIR = /mingw/lib/gcc/mingw32/3.4.5/include
CPPOPTS = -DCOMPILER=$(COMPILER)

# BINDIR:   the directory where cc1 resides
BINDIR = /mingw/libexec/gcc/mingw32/3.4.5
cpp_call = $(BINDIR)/cc1.exe
cpu = i386
#cpu = x86_64
endif
endif

LIBDIR = /usr/local/lib

ifneq   ($(MALLOC), )
ifeq    ($(MALLOC), KMMALLOC)
        LINKFLAGS += -lkmmalloc_debug
        MEM_MACRO = -D_MEM_DEBUG -DXMALLOC
endif
        MEM_MACRO += -D$(MALLOC)
else
        MEM_MACRO =
endif

OBJS = main.o directive.o eval.o expand.o support.o system.o mbchar.o

$(NAME): $(OBJS)
	$(CC) $(OBJS) $(LINKFLAGS)
ifeq    ($(COMPILER), GNUC)
	$(CC) cc1.c -o cc1.exe
endif

PREPROCESSED = 0

ifeq	($(PREPROCESSED), 1)
CMACRO = -DPREPROCESSED
# Make a "pre-preprocessed" header file to recompile XCPP with XCPP.
xcpp.H	: system.H noconfig.H internal.H
ifeq    ($(COMPILER), GNUC)
	$(CC) -v -E -Wp,-b $(CPPFLAGS) $(CPPOPTS) $(MEM_MACRO) -o xcpp.H preproc.c
else
	@echo "Do 'sudo make COMPILER=GNUC install' prior to recompile."
	@echo "Then, do 'make COMPILER=GNUC PREPROCESSED=1'."
	@exit
endif
$(OBJS) : xcpp.H
else
CMACRO = $(CPPOPTS) $(MEM_MACRO)
$(OBJS) : noconfig.H
main.o directive.o eval.o expand.o support.o system.o mbchar.o:   \
        system.H internal.H
endif

.c.o	:
	$(CC) $(CFLAGS) $(CMACRO) $(CPPFLAGS) $<

install :
	install -s -b $(NAME).exe $(BINDIR)/$(NAME).exe
ifeq    ($(COMPILER), GNUC)
	@./set_xcpp.sh '$(GCCDIR)' '$(gcc_maj_ver)' '$(gcc_min_ver)'    \
            '$(cpp_call)' '$(CC)' '$(CXX)' 'x$(CPPFLAGS)' 'x.exe' 'ln -s'   \
            '$(INCDIR)' SYS_MINGW $(cpu)
endif

clean	:
	-rm *.o *.so *.exe cc1.exe xcpp.H xcpp.err libxcpp.*

uninstall:
	rm -f $(BINDIR)/$(NAME).exe
ifeq    ($(COMPILER), GNUC)
	@./unset_xcpp.sh '$(GCCDIR)' '$(gcc_maj_ver)' '$(gcc_min_ver)'   \
            '$(cpp_call)' '$(CC)' '$(CXX)' 'x.exe' 'ln -s' '$(INCDIR)' SYS_MINGW
endif

ifeq    ($(COMPILER), )
ifeq    ($(XCPP_LIB), 1)
# compiler-independent-build and XCPP_LIB is specified:
CFLAGS += -DXCPP_LIB

xcpplib :   xcpplib_a xcpplib_dll

xcpplib_a:  $(OBJS)
	ar -rv libxcpp.a $(OBJS)

# DLL
DLL_VER = 0
SOBJS = main.so directive.so eval.so expand.so support.so system.so mbchar.so
.SUFFIXES: .so
.c.so   :
	$(CC) $(CFLAGS) $(MEM_MACRO) -DDLL_EXPORT -c -o $*.so $*.c
# -fPIC is not necessary for MinGW
xcpplib_dll: $(SOBJS)
	$(CC) -shared $(SOBJS) -o libxcpp-$(DLL_VER).dll -Wl,--enable-auto-image-base,--out-implib,libxcpp.dll.a

xcpplib_install:
	cp libxcpp.a libxcpp.dll.a $(LIBDIR)
	cp libxcpp-$(DLL_VER).dll $(BINDIR)
	ranlib $(LIBDIR)/libxcpp.a
	cp xcpp_lib.h xcpp_out.h $(INCDIR)
	$(CC) -o $(NAME) main_libxcpp.c $(LIBDIR)/libxcpp.dll.a
	install -s -b $(NAME).exe $(BINDIR)/$(NAME).exe
xcpplib_uninstall:
	rm -f $(LIBDIR)/libxcpp.a $(LIBDIR)/libxcpp.dll.a $(BINDIR)/libxcpp-$(DLL_VER).dll
	rm -f $(BINDIR)/$(NAME).exe
	rm -f $(INCDIR)/xcpp*
endif

# use xcpp as a subroutine from testmain.c
ifeq    ($(OUT2MEM), 1)
# output to memory buffer
CFLAGS += -DOUT2MEM
endif
TMAIN_LINKFLAGS = testmain.o -o testmain.exe
ifeq    ($(DLL_IMPORT), 1)
TMAIN_LINKFLAGS += $(LIBDIR)/libxcpp.dll.a
CFLAGS += -DDLL_IMPORT
else
TMAIN_LINKFLAGS += $(LIBDIR)/libxcpp.a
endif
ifeq    ($(MALLOC), KMMALLOC)
    TMAIN_LINKFLAGS += -lkmmalloc_debug
endif
testmain :   testmain.o
	$(CC) $(TMAIN_LINKFLAGS)
testmain_install :
	install -s testmain.exe $(BINDIR)/testmain.exe
testmain_uninstall   :
	rm -f $(BINDIR)/testmain.exe

endif
