## Process this file with automake to produce Makefile.in

AUTOMAKE_OPTIONS = foreign

SUBDIRS = src

if REPLACE_CPP
SUBDIRS += . tests
man_page = xcpp-gcc
check_cpp14_flags = -undef
check_cpp17_flags = -undef -std=c++17
else
man_page = xcpp
endif
man1_MANS = $(man_page).1

EXTRA_DIST = $(top_srcdir)/contributing.md $(top_srcdir)/LICENSE $(top_srcdir)/INSTALL*   \
  $(top_srcdir)/NEWS    \
  $(top_srcdir)/xcpp.1 $(top_srcdir)/xcpp-gcc.1    \
  $(top_srcdir)/config/cygwin_root $(top_srcdir)/config/mingw_root    \
  $(top_srcdir)/config/mb_big5 $(top_srcdir)/config/mb_jis    \
  $(top_srcdir)/config/mb_sjis $(top_srcdir)/config/cxx17-alignment.sh    \
  $(top_srcdir)/src/preproc.c $(top_srcdir)/src/noconfig.H  \
  $(top_srcdir)/src/cc1.c $(top_srcdir)/src/*set_xcpp.sh 	\
  $(top_srcdir)/src/testmain.c $(top_srcdir)/src/xcpp_lib.def	\
  $(top_srcdir)/tests/*_test.sh $(top_srcdir)/noconfig  \
  $(top_srcdir)/cpp-test $(top_srcdir)/test-t    \
  $(top_srcdir)/test-c $(top_srcdir)/test-l $(top_srcdir)/tool  \
  $(top_srcdir)/doc $(top_srcdir)/doc-jp

check-local:
	$(SHELL) "$(srcdir)/tests/cxx14_test.sh" "./src/xcpp$(EXEEXT)" $(check_cpp14_flags)
	XCPP_EXPECT_NEW_ALIGNMENT=`sed -n 's/^#define XCPP_DEFAULT_NEW_ALIGNMENT "\(.*\)"$$/\1/p' src/config.h` \
	    XCPP_EXPECT_CHAR_UNSIGNED=`sed -n 's/^#define XCPP_TARGET_CHAR_UNSIGNED \([01]\)$$/\1/p' src/config.h` \
	    XCPP_EXPECT_WCHAR_BITS=`sed -n 's/^#define XCPP_TARGET_WCHAR_BITS \([0-9]*\)$$/\1/p' src/config.h` \
	    XCPP_EXPECT_WCHAR_UNSIGNED=`sed -n 's/^#define XCPP_TARGET_WCHAR_UNSIGNED \([01]\)$$/\1/p' src/config.h` \
	    XCPP_EXPECT_HOSTED=`sed -n 's/^#define XCPP_TARGET_HOSTED \([01]\)$$/\1/p' src/config.h` \
	    XCPP_EXPECT_THREADS=`sed -n 's/^#define XCPP_TARGET_THREADS 1$$/1/p' src/config.h` \
	    XCPP_EXPECT_STRICT_POINTER_SAFETY=`sed -n 's/^#define XCPP_TARGET_STRICT_POINTER_SAFETY 1$$/1/p' src/config.h` \
	    XCPP_EXPECT_LEGACY_UCN=`sed -n 's/^#define XCPP_HAVE_ICONV 1$$/1/p' src/config.h` \
	    $(SHELL) "$(srcdir)/tests/cxx17_test.sh" "./src/xcpp$(EXEEXT)" $(check_cpp17_flags)
	XCPP_EXPECT_LEGACY_UCN=`sed -n 's/^#define XCPP_HAVE_ICONV 1$$/1/p' src/config.h` \
	    XCPP_TEST_WINDOWS_ARGV=`sed -n 's/^#define XCPP_LIB 1$$/0/p' src/config.h` \
	    $(SHELL) "$(srcdir)/tests/has_include_test.sh" "./src/xcpp$(EXEEXT)" $(check_cpp17_flags)
	$(SHELL) "$(srcdir)/tests/cxx17_macro_test.sh" "./src/xcpp$(EXEEXT)" $(check_cpp17_flags)

.PHONY: check-local

if ! REPLACE_CPP 
install-exec-hook:
	$(top_srcdir)/config/install-sh -d "$(DESTDIR)$(prefix)/share/doc/xcpp"
	cp -pf $(top_srcdir)/LICENSE $(top_srcdir)/README $(top_srcdir)/NEWS \
            $(DESTDIR)$(prefix)/share/doc/xcpp
	cp -pf $(top_srcdir)/doc/xcpp-manual.html   \
            $(DESTDIR)$(prefix)/share/doc/xcpp
	cp -pf $(top_srcdir)/doc-jp/xcpp-manual.html   \
            $(DESTDIR)$(prefix)/share/doc/xcpp/xcpp-manual-jp.html
uninstall-hook:
	rm -rf $(DESTDIR)$(prefix)/share/doc/xcpp
endif

