PROG=xcat

CC      = cc
CFLAGS  = -ggdb -std=c11 -Wall -Wextra -O2 -D_XOPEN_SOURCE=700 \
          $(shell pkg-config --cflags x11 xft fontconfig)

LDLIBS  = $(shell pkg-config --libs x11 xft fontconfig)   

HDRS = xcat.h buffer.h utf8.h display.h menu.h find.h \
       filepicker.h clipboard.h fileio.h  help.h input.h

SRCS = main.c buffer.c utf8.c display.c menu.c find.c \
       filepicker.c clipboard.c fileio.c help.c  input.c

OBJS = $(SRCS:.c=.o)

DESTDIR=~

all: $(PROG)

xcat: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) xcat

upload:
	@sed -e 's/^# //'  <<'EOF' ; \
# \
# This is $(PROG), part of a suite of programs to help integrate \
# the command line and GUI on POSIX-compatible systems. The \
# tools are written in POSIX C. They include: \
# - xcat, a drop-in for cat(1) that reads its inputs, allows \
#   editing, and writes it output \
# - xpick, accepts a list of file and directory names, lets user \
#   pick names to output \
# - xhelp, bringing together man, info, --help output, and other \
#   sources of help for running POSIX programs \
# This file is the source code for $(PROG) concatenated in the form:  \
# [blank line] \
# /* [filename] */ \
# [blank line] \
# [file contents] \
# \
# Note: README.md may be out of date; the purpose of this upload \
# may be to get your advice in updating it. \
EOF
	@for f in README.md Makefile $(HDRS) $(SRCS); do \
		echo ; echo "/* $$f */" ; echo ; cat $$f ; \
	done

install: xcat 
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 755 xcat $(DESTDIR)$(PREFIX)/bin/

backup:
	@read -p "Comment for backup: " comment; \
	stamp=$$(date +%Y%m%d-%H%M%S); \
	mkdir -p old; \
	echo "$$comment" > $(PROG)-$${stamp}.txt; \
	tar cf old/$(PROG)-$${stamp}.tar $(PROG)-$${stamp}.txt \
		$(SRCS) Makefile  ;  \
	echo "backed up to old/$(PROG)-$${stamp}.tar ($$comment)"; \
	tar -tvf old/$(PROG)-$${stamp}.tar ; \
	mv $(PROG)-$${stamp}.txt old ; \
	ls -l old/$(PROG)-$${stamp}.tar

.PHONY: all clean backup upload install
