# makefile to compile XCPP version 2.7.1 and later for Visual C / nmake
#       2008/11 kmatsui
# You must first edit BINDIR, LIBDIR and INCDIR according to your system.
# To make compiler-independent-build of XCPP do:
#       nmake
# To make Visual-C-specific-build of XCPP do:
#       nmake COMPILER=MSC
# To re-compile XCPP using Visual-C-specific-build of XCPP do:
#       nmake COMPILER=MSC PREPROCESSED=1
# To link kmmalloc V.2.5.3 (malloc() package of kmatsui) or later do:
#   (Note: Visual C 2005 and 2008 cannot coexist with kmmalloc)
#       nmake [PREPROCESSED=1] KMMALLOC=1
# To make xcpp.lib (subroutine-build of xcpp) do:
#       nmake XCPP_LIB=1 xcpplib
#       nmake XCPP_LIB=1 xcpplib_install
# To make testmain.c (sample to use xcpp.lib) against xcpp.lib do
#   (add 'DLL_IMPORT=1' to link against the DLL):
#       nmake [OUT2MEM=1] testmain
#       nmake [OUT2MEM=1] testmain_install
# To use this Makefile in IDE of Visual C, include $(targ)_install target
#	in $(targ) target, since the IDE can't handle install target.

NAME = xcpp

CC = cl
CFLAGS = $(CFLAGS) -Za -c	# -Zi
	# Add -Zi for debugging on Visual C / IDE
LINKFLAGS = -Fe$(NAME)	# -Zi
CPPFLAGS = $(CPPFLAGS) -D_CRT_SECURE_NO_DEPRECATE # -Za
	# -D_CRT_SECURE_NO_DEPRECATE for Visual C 2005, 2008
	# -Za should not be specified for compiler-independent-built XCPP

!if "$(COMPILER)"=="MSC"
CPPFLAGS = $(CPPFLAGS) -DCOMPILER=MSC
# BINDIR : Adjust to your system.
#	for Visual C 2003
#BINDIR = "$(MSVCDIR)"\bin
#	for Visual C 2005, 2008
BINDIR = "$(VCINSTALLDIR)"\bin
!else
# compiler-independent-build: use compiler-independent directory
BINDIR = \PUB\bin
!endif

!ifdef KMMALLOC
MEM_MACRO = -DKMMALLOC -D_MEM_DEBUG -DXMALLOC
MEMLIB = kmmalloc_debug.lib
!else
MEM_MACRO =
MEMLIB =
!endif

OBJS = main.obj directive.obj eval.obj expand.obj support.obj system.obj \
        mbchar.obj

$(NAME).exe : $(OBJS)
	$(CC) $(LINKFLAGS) $(OBJS) $(MEMLIB)
#install :
# Visual C++ / IDE "makefile project" does not have "make install" command
	copy /b $(NAME).exe $(BINDIR)\$(NAME).exe

!ifdef PREPROCESSED
# make a "pre-preprocessed" header file to recompile XCPP with XCPP.
xcpp.H	: system.H internal.H
	$(BINDIR)\$(NAME) $(CPPFLAGS) $(LANG) $(MEM_MACRO) preproc.c xcpp.H
$(OBJS) : xcpp.H
system.H: noconfig.H
!else
$(OBJS) : noconfig.H
main.obj directive.obj eval.obj expand.obj support.obj system.obj mbchar.obj: \
        system.H internal.H
!endif

!ifdef PREPROCESSED
.c.obj	:
	$(BINDIR)\$(NAME) -DPREPROCESSED $(CPPFLAGS) $< $(<B).i
	$(CC) $(CFLAGS) -TC $(<B).i
!else
.c.obj	:
	$(CC) $(CFLAGS) $(CPPFLAGS) $(MEM_MACRO) $<
!endif

clean	:
	-del *.obj *.i xcpp.H *.exe *.lib *.dll *.exp *.so

!ifdef	XCPP_LIB
#LIBDIR = "$(MSVCDIR)"\lib
LIBDIR = "$(VCINSTALLDIR)"\lib
INCDIR = "$(VCINSTALLDIR)"\include
CFLAGS = $(CFLAGS) -DXCPP_LIB

xcpplib: xcpplib_lib xcpplib_dll
# To use in Visual C IDE
#xcpplib: xcpplib_lib xcpplib_dll xcpplib_install

# Debug mode: Do 'nmake DEBUG=1 ...'
!ifdef DEBUG
CFLAGS = $(CFLAGS) -MDd -D_DEBUG
LIBSUFFIX = d
!else
CFLAGS = $(CFLAGS) -O2 -MD -DNDEBUG
!endif

xcpplib_lib:	$(OBJS)
	lib -out:xcpp$(LIBSUFFIX).lib $(OBJS)

# DLL
DLL_VER = 0
SOBJS = main.so directive.so eval.so expand.so support.so system.so mbchar.so
.SUFFIXES: .so
.c.so	:
	$(CC) $(CFLAGS) $(CPPFLAGS) $(MEM_MACRO) -DDLL_EXPORT -TC -Fo$*.so $<
xcpplib_dll:	$(SOBJS)
	$(CC) -LD -Fexcpp$(DLL_VER)$(LIBSUFFIX) $(SOBJS) $(MEMLIB)
xcpplib_install:
	copy xcpp$(LIBSUFFIX).lib $(LIBDIR)
	copy xcpp$(DLL_VER)$(LIBSUFFIX).lib $(LIBDIR)
	copy xcpp$(DLL_VER)$(LIBSUFFIX).dll $(BINDIR)
	copy xcpp_lib.h $(INCDIR)
	copy xcpp_out.h $(INCDIR)
	$(CC) main_libxcpp.c -Fe$(NAME).exe 	\
			$(LIBDIR)\xcpp$(DLL_VER)$(LIBSUFFIX).lib	\
			-link -force:multiple
	copy $(NAME).exe $(BINDIR)
xcpplib_uninstall:
	del $(LIBDIR)\xcpp$(LIBSUFFIX).lib	\
			$(LIBDIR)\xcpp$(DLL_VER)$(LIBSUFFIX).lib	\
			$(BINDIR)\xcpp$(DLL_VER)$(LIBSUFFIX).dll
	del $(BINDIR)\$(NAME).exe
	del $(INCDIR)\xcpp*
!endif

# use xcpp as a subroutine from testmain.c
!ifdef	DLL_IMPORT
CFLAGS = $(CFLAGS) -DDLL_IMPORT
LINKLIB = xcpp$(DLL_VER)$(LIBSUFFIX).lib
!else
LINKLIB = xcpp$(LIBSUFFIX).lib
!endif
TMAIN_LINKFLAGS = testmain.obj -Fetestmain.exe $(LIBDIR)\$(LINKLIB) \
			-link -force:multiple
!ifdef	OUT2MEM
# output to memory buffer
CFLAGS = $(CFLAGS) -DOUT2MEM
!endif
testmain	: testmain.obj
	$(CC) $(TMAIN_LINKFLAGS)
testmain_install	:
	copy testmain.exe $(BINDIR)
testmain_uninstall	:
	del $(BINDIR)\testmain.exe
