#
# Makefile for building Advanced Rogue 7.7 with gcc or clang, on Linux
# and on FreeBSD, NetBSD and OpenBSD.
#
# CFLAGS may be replaced.  REQUIRED is what the 1986 source needs:
#
#   -std=gnu89 -w	C from before the 1989 standard, and quiet about it
#   -Wno-return-type -Wno-int-conversion -Wno-incompatible-pointer-types
#			clang, and gcc from 14 on, make errors of these in
#			old C; a compiler ignores the ones it does not know
#   -fsigned-char	a char is taken to be able to hold a negative number
#   -D_FILE_OFFSET_BITS=64
#			stat() works on any file on a 32-bit system as well
#   -DUSG5_2		the System V Release 2 version of the game, which
#			uses only what curses itself offers
#
# SCOREFILE says where the scores are kept.
# 'make install' makes the score file, empty.  After changing SCOREFILE
# or DEFS, 'make clean' first.
# The wizard's password is checked with crypt(), which is in a library
# of its own on Linux, FreeBSD and NetBSD.  Where it is in the C library,
# as on OpenBSD, CRLIB=-lcurses.
#
CC=	cc
CFLAGS=	-O2 -g
SCOREFILE= $(HOME)/.local/games/arogue7.7/scorefile
SF=	-DSCOREFILE='"$(SCOREFILE)"'
REQUIRED= -std=gnu89 -w -Wno-return-type -Wno-int-conversion \
	-Wno-incompatible-pointer-types -fsigned-char \
	-D_FILE_OFFSET_BITS=64 -DUSG5_2 $(SF) $(DEFS)
CRLIB=	-lcurses -lcrypt
HDRS=	rogue.h mach_dep.h network.h
OBJS=	vers.o actions.o chase.o command.o daemon.o daemons.o eat.o \
	effects.o fight.o encumb.o init.o io.o list.o main.o maze.o \
	misc.o monsters.o move.o new_level.o options.o outside.o pack.o \
	passages.o player.o potions.o rg.o rings.o rip.o rooms.o save.o \
	scrolls.o sticks.o things.o trader.o util.o weapons.o wear.o \
	wizard.o rogue.o

rogue: $(OBJS)
	$(CC) $(CFLAGS) $(REQUIRED) $(LDFLAGS) -o rogue $(OBJS) $(CRLIB)

.c.o:
	$(CC) $(CFLAGS) $(REQUIRED) -c $<

$(OBJS): $(HDRS)

.PHONY: install check clean

install:
	(umask 022 && mkdir -p "$$(dirname "$(SCOREFILE)")")
	test -f "$(SCOREFILE)" || (umask 077 && : > "$(SCOREFILE)")

#
# 'make check' builds check/rogue with the address
# sanitizer, which stops it with a report on any use of memory outside
# what it may use.  DUMP keeps rogue from catching the fault signals.
#
check:
	mkdir -p check
	cd check && ln -sf ../*.c ../*.h ../Makefile . && \
	$(MAKE) rogue \
	    DEFS="-DDUMP -fsanitize=address -fno-omit-frame-pointer"

clean:
	rm -f $(OBJS) rogue
	rm -rf check
