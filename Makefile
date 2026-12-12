CC      = cc
CFLAGS  = -std=c11 -Wall -Wextra -O2 -D_XOPEN_SOURCE=700 \
          $(shell pkg-config --cflags x11 xft)

LDLIBS  = $(shell pkg-config --libs x11 xft)   

HDRS = xcat.h buffer.h utf8.h display.h menu.h find.h \
       filepicker.h clipboard.h fileio.h input.h

SRCS = main.c buffer.c utf8.c display.c menu.c find.c \
       filepicker.c clipboard.c fileio.c input.c

OBJS = $(SRCS:.c=.o)

PROG=xcat
DESTDIR=~

all: $(PROG)

xcat: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) xcat

upload:
	@for f in Makefile $(HDRS) $(SRCS); do \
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
