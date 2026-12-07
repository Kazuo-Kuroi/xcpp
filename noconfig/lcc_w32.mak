# makefile to compile XCPP version 2.7.1 and later for LCC-Win32 / LCC make
#       2008/11 kmatsui
# You must first edit BINDIR, INCDIR and LIBDIR  according to your system.
# To compile XCPP do:
#       make
#       make install
# To re-compile XCPP using compiled XCPP, edit this makefile and do:
#       make
#       make install
# To link malloc() package of kmatsui, edit this makefile and do:
#       make
#       make install
# To make subroutine-build of XCPP, edit this makefile and do:
#       make xcpplib
#       make xcpplib_install
# To make testmain using libxcpp do:
#       make testmain
#       make testmain_install

NAME = xcpp.exe
CC = lcc
CFLAGS = -A
LINKFLAGS = -s -o $(NAME)
#BINDIR = \PUBLIC\COMPILERS\LCC\bin
	# Adjust for your system
BINDIR = \PUBLIC\BIN

CPPOPTS= -DCOMPILER=LCC
	# LCC-specific-build

# To link kmatsui's malloc()
#MEMLIB = kmmalloc_debug.lib
#MEM_MACRO = -DKMMALLOC -D_MEM_DEBUG -DXMALLOC
# else
MEMLIB =
MEM_MACRO =

OBJS = main.obj directive.obj eval.obj expand.obj support.obj system.obj  \
	mbchar.obj

$(NAME) : $(OBJS)
	lcclnk $(LINKFLAGS) *.obj $(MEMLIB)

PREPROCESSED = 0
CMACRO = $(MEM_MACRO)
$(OBJS) : noconfig.H
main.obj directive.obj eval.obj expand.obj support.obj system.obj mbchar.obj: \
		system.H internal.H
# To make XCPP using XCPP itself, comment out the above 5 lines and
#		uncomment the next 5 lines.
#PREPROCESSED = 1
#CMACRO =
#xcpp.H : system.H noconfig.H internal.H
#	$(BINDIR)\$(NAME) $(CPPOPTS) $(MEM_MACRO) preproc.c xcpp.H
#$(OBJS) : xcpp.H

CPPFLAGS = -DPREPROCESSED=$(PREPROCESSED)
.c.obj	:
	$(CC) $(CFLAGS) $(CPPFLAGS) $(CPPOPTS) $(CMACRO) $<
# To make XCPP using XCPP itself, comment out the above line and
#		uncomment the next 2 lines.
#	$(BINDIR)\$(NAME) $(CPPFLAGS) $< _$<
#	$(CC) $(CFLAGS) $(CMACRO) _$<

install :
	copy $(NAME) $(BINDIR)\$(NAME)

clean	:
	-del *.obj *.exe xcpp.H *.lib *.dll *.exp _*.c

LIBDIR = \PUBLIC\COMPILERS\LCC\lib
INCDIR = \PUBLIC\COMPILERS\LCC\include
# For subroutine-build, uncomment the following line.
#CFLAGS = -A -DXCPP_LIB=1 -DDLL_EXPORT $(MEM_MACRO)
DLL_VER = 0

xcpplib: xcpplib_lib xcpplib_dll

xcpplib_lib:	$(OBJS)
	# lcclib does not work if the output file already exists.
	-del xcpp.lib
	lcclib -out:xcpp.lib $(OBJS)

xcpplib_dll:	$(OBJS)
	lcclnk -dll -S $(OBJS) $(MEMLIB) xcpp_lib.def

xcpplib_install:
	copy xcpp.lib $(LIBDIR)
	copy xcpp$(DLL_VER).lib $(LIBDIR)
	copy xcpp$(DLL_VER).dll $(BINDIR)
	copy xcpp_lib.h $(INCDIR)
	copy xcpp_out.h $(INCDIR)
	$(CC) -c main_libxcpp.c
	lcclnk -o $(NAME) main_libxcpp.obj xcpp$(DLL_VER).lib
	copy $(NAME) $(BINDIR)

xcpplib_uninstall:
	del $(LIBDIR)\xcpp.lib $(LIBDIR)\xcpp$(DLL_VER).lib \
            $(BINDIR)\xcpp$(DLL_VER).dll
	del $(BINDIR)\$(NAME)
	del $(INCDIR)\xcpp*

# To use xcpp as a subroutine from testmain.c, uncomment the following lines.
# To output to memory buffer, uncomment the next line.
#CFLAGS = -A -DOUT2MEM -DDLL_IMPORT
#TMAIN_LINKFLAGS = -o testmain.exe testmain.obj xcpp$(DLL_VER).lib $(MEMLIB)
#testmain	:	testmain.obj
#	lcclnk $(TMAIN_LINKFLAGS)
#testmain_install	:
#	copy testmain.exe $(BINDIR)
#testmain_uninstall	:
#	del $(BINDIR)\testmain.exe
