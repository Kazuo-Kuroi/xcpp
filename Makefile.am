## Process this file with automake to produce Makefile.in

AUTOMAKE_OPTIONS = foreign

SUBDIRS = src

if REPLACE_CPP
SUBDIRS += tests .
man_page = xcpp-gcc
else
man_page = xcpp
endif
man1_MANS = $(man_page).1

EXTRA_DIST = $(top_srcdir)/contributing.md $(top_srcdir)/LICENSE $(top_srcdir)/INSTALL*   \
  $(top_srcdir)/ChangeLog.old $(top_srcdir)/NEWS    \
  $(top_srcdir)/xcpp.1 $(top_srcdir)/xcpp-gcc.1 $(top_srcdir)/config    \
  $(top_srcdir)/src/preproc.c $(top_srcdir)/src/noconfig.H  \
  $(top_srcdir)/src/cc1.c $(top_srcdir)/src/*set_xcpp.sh 	\
  $(top_srcdir)/src/testmain.c $(top_srcdir)/src/xcpp_lib.def	\
  $(top_srcdir)/tests/*_test.sh $(top_srcdir)/noconfig  \
  $(top_srcdir)/cpp-test $(top_srcdir)/test-t    \
  $(top_srcdir)/test-c $(top_srcdir)/test-l $(top_srcdir)/tool  \
  $(top_srcdir)/doc $(top_srcdir)/doc-jp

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

