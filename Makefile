#
# Makefile for rogue
#
# Advanced Rogue
# Copyright (C) 1984, 1985, 1986 Michael Morgan, Ken Dalka and AT&T
# All rights reserved.
#
# Based on "Rogue: Exploring the Dungeons of Doom"
# Copyright (C) 1980, 1981 Michael Toy, Ken Arnold and Glenn Wichman
# All rights reserved.
#
# See the file LICENSE.TXT for full copyright and licensing information.
#

#
# Makefile for rogue
#

HDRS=	rogue.h mach_dep.h network.h
OBJS=	vers.o		\
	actions.o	\
	chase.o		\
	command.o	\
	daemon.o	\
	daemons.o	\
	eat.o		\
	effects.o	\
	fight.o		\
	encumb.o	\
	init.o		\
	io.o		\
	list.o		\
	main.o		\
	maze.o		\
	misc.o		\
	monsters.o	\
	move.o		\
	new_level.o	\
	options.o	\
	outside.o	\
	pack.o		\
	passages.o	\
	player.o	\
	potions.o	\
	rings.o		\
	rip.o		\
	rooms.o		\
	save.o		\
	scrolls.o	\
	sticks.o	\
	things.o	\
	trader.o	\
	util.o		\
	weapons.o	\
	wear.o		\
	wizard.o	\
	rogue.o	

CFILES=	vers.c		\
	actions.c	\
	chase.c		\
	command.c	\
	daemon.c	\
	daemons.c	\
	eat.c		\
	effects.c	\
	fight.c		\
	encumb.c	\
	init.c		\
	io.c		\
	list.c		\
	main.c		\
	maze.c		\
	misc.c		\
	monsters.c	\
	move.c		\
	new_level.c	\
	options.c	\
	outside.c	\
	pack.c		\
	passages.c	\
	player.c	\
	potions.c	\
	rings.c		\
	rip.c		\
	rooms.c		\
	save.c		\
	scrolls.c	\
	sticks.c	\
	things.c	\
	trader.c	\
	util.c		\
	weapons.c	\
	wear.c		\
	wizard.c	\
	rogue.c	


# Define -DUSG5_2 as an option to CFLAGS if you are running System V Release 2.
# Define -DUSG5_0 as an option to CFLAGS if you are running System V Release 0.
# For a BSD installation, the makefile will automatically set the -DBSD option.
#
# There are ifdefs in the code for PC7300.  Do NOT define this flag unless you
# have the modified libtam.a package.  This package is not currently available
# in the Toolchest or TOADS database.  Rogue will run on the UNIX PC without
# it, but it will not use the hardware windowing features.  Be sure, though, to
# set -DUSG5_0 (for PC releases at least through 3.0)..
#
# Use the -g option only if you want the symbol table available for debugging.
#
CFLAGS=-c -O -DUSG5_2
LDFLAGS=-s
CC=cc

# For System V Release 2, curses and terminfo are available via the -lcurses
# library call.  If that is not available, set CURSESLIB to the path name
# of the archive file containing your curses library and TERMLIB to the path
# name of the archive file containing your termcap or terminfo library.
# With the UNIX PC, through release 3.0 (at least), set CURSESLIB to -lcurses
# and TERMLIB to -ltermlib
#
# Note that for System V Release 2, -lcurses automatically includes
# the terminfo library.  For BSD systems, the makefile takes care
# of including the curses and termcap libraries.
#
CURSESLIB=-lcurses
TERMLIB=
SHLIB=-lc_s

#
# If you have fixes to the terminfo routines, define them in TERMOBJ.
# For instance, the standard terminfo library does not erase to the end of
# the line correctly for terminals without a built-in clear-to-end-of-line
# feature.  So we use a replacement:
#
# TERMOBJ=$(HOME)/src/rogue/terminfo/clreolinln.o
#
TERMOBJ=

a.out: $(HDRS) $(OBJS)
	@if test -f /vmunix \
	     ;then echo $(CC) $(LDFLAGS) $(OBJS) -lcurses -ltermlib \
	     ;$(CC) $(LDFLAGS) $(OBJS) -lcurses -ltermlib \
	     ;else echo $(CC) $(LDFLAGS) $(OBJS) $(TERMOBJ) $(CURSESLIB) $(TERMLIB) $(SHLIB) \
	     ;$(CC) $(LDFLAGS) $(OBJS) $(TERMOBJ) $(CURSESLIB) $(TERMLIB) $(SHLIB) ;fi
	size a.out

rogue: a.out
	mv a.out rogue

actions.o:	rogue.h
chase.o:	rogue.h
command.o:	rogue.h
command.o:	mach_dep.h
daemon.o:	rogue.h
daemons.o:	rogue.h
eat.o:		rogue.h
edit.o:		mach_dep.h
edit.o:		rogue.h
effects.o:	rogue.h
encumb.o:	rogue.h
fight.o:	rogue.h
init.o:		rogue.h
init.o:		mach_dep.h
io.o:		rogue.h
list.o:		rogue.h
main.o:		mach_dep.h
main.o:		network.h
main.o:		rogue.h
maze.o:		rogue.h
misc.o:		rogue.h
monsters.o:	rogue.h
move.o:		rogue.h
new_level.o:	rogue.h
options.o:	rogue.h
outside.o:	rogue.h
pack.o:		rogue.h
passages.o:	rogue.h
player.o:	rogue.h
potions.o:	rogue.h
rings.o:	rogue.h
rip.o:		mach_dep.h
rip.o:		network.h
rip.o:		rogue.h
rogue.o:	rogue.h
rooms.o:	rogue.h
save.o:		rogue.h
save.o:		mach_dep.h
scrolls.o:	rogue.h
sticks.o:	rogue.h
things.o:	rogue.h
trader.o:	rogue.h
util.o:		rogue.h
weapons.o:	rogue.h
wear.o:		rogue.h
wizard.o:	rogue.h

install: rogue
	chmod 111 rogue
	mv rogue /usr/games/rogue
	touch /usr/games/lib/rogue_roll
	chmod 666 /usr/games/lib/rogue_roll

lint:  
	lint -xb -DUSG5_2 $(CFILES)  > linterrs

clean: shrink

shrink:
	rm -f $(OBJS) core rogue *.out ? rogue.tar

count:
	wc -l $(HDRS) $(CFILES)

realcount:
	if test -f /vmunix \
	     ;then cc -E -DBSD $(CFILES) | ssp - | wc -l \
	     ;else cc -E $(CFILES) | ssp - | wc -l ;fi

edit:  edit.o  
	if test -f /vmunix \
	     ;then $(CC) $(LDFLAGS) -DBSD edit.o -o edit \
	     ;else $(CC) $(LDFLAGS) edit.o -o edit ;fi

.c.o:
	@if test -f /vmunix \
	     ;then echo $(CC) $(CFLAGS) -DBSD $< \
	     ;$(CC) $(CFLAGS) -DBSD $< \
	     ;else echo $(CC) $(CFLAGS) $< \
	     ;$(CC) $(CFLAGS) $< ;fi
