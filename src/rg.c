/*
 * Saved games, and records of games that have ended.
 *
 * In 1986 a saved game was a copy of the game's memory.  That can no
 * longer be read back, so a game is saved here as what makes it: how it
 * started, and every key it was played with.  Rogue takes all its
 * chances from one seed, the dungeon number, and nothing in it moves
 * but when a key is read, so the same start and the same keys always
 * make the same game.  Restoring a game starts it again and plays its
 * keys back to it, with nothing drawn, until it stands where it was
 * saved.
 *
 * What this file is to do:
 *
 *  - Give back exactly the game that was saved.  A number worked out
 *    from the game as it is saved, by rg_state(), goes in the file as
 *    its check.  The game played back has to come to the same number,
 *    or it is refused as out of date: that is what a rogue whose game
 *    has changed comes to, or a file whose keys have been altered.
 *
 *  - Save a game only as it stood when it last waited for a command,
 *    whether an S saves it or the end of its input does.  A game that
 *    is given back is then always waiting for a command, and never in
 *    the middle of one, at a question that is no longer on the screen.
 *
 *  - Keep a saved game from being used twice, as 1986 did.  The file is
 *    removed once it has been played back and found good.
 *
 *  - Trust nothing in a file.  Anyone can write one, so everything in
 *    its head is checked before it is used, and while its keys are
 *    played back the game starts no shell, writes no file and records
 *    no score.
 *
 *  - Keep out of a file what does not belong in one.  The wizard's
 *    password is never written, only whether it was right.
 *
 *  - Let someone else check a score.  When ROGUE_RECORD in the
 *    environment names a file, a game that score() is about to record
 *    is written there first, in the form of a saved game, with a line
 *    that says how it ended.  Restoring that file plays the game again
 *    and says whether it ends as the file says, and exits: with 0 if it
 *    does, 1 if it does not, and 2 for a wizard's game, which is not
 *    played at all.  A server of scores can go by that: a saved game
 *    given to it in place of a record is handed to a player who is not
 *    there, and exits with 1 at the end of its input.  A game that
 *    ends without being scored, as on a signal or at the end of its
 *    input, is not recorded, nor is one that a fault ends.
 *
 * How the rest of the game comes here:
 *
 *	readchar()	asks rg_replay() for a key being played back, and
 *			gives rg_key() each key it reads from the player
 *	command()	tells rg_safe() when it is about to read a
 *			command; S is save_game(), and ^P asks rg_passwd()
 *	auto_save()	asks rg_saveable() whether there is a game to save
 *	save.c		save_file() writes a game with rg_save(), and
 *			restore() reads one with rg_load(), asks
 *			rg_checking() whether it is a record, and starts
 *			it with rg_play()
 *	score()		tells rg_result() how the game ended
 *	showpack(), total_winner()
 *			wait with rg_space() once it has
 *	rogue.h		sends refresh() and wrefresh() to rg_wrefresh(),
 *			and erasechar() and killchar() to rg_erasechar()
 *			and rg_killchar()
 *	main(), playit(), shell()
 *			ask rg_playing() whether to leave the dungeon
 *			number, the options and the world alone
 *	auto_save(), fatal(), byebye()
 *			ask it too, and have rg_refuse() give up on a
 *			file whose playing back they are cutting short
 *
 * A restore, from start to finish:
 *
 *  1. restore() opens the file and reads the version; rg_load() reads
 *     the rest and checks it.
 *  2. rg_play() sets the dungeon number, the options and the size of
 *     the screen as they were, and restore() returns to main().
 *  3. main() goes on as for a new game and makes the same dungeon.  The
 *     game starts to read keys, and rg_replay() gives it the saved ones.
 *  4. When they are gone, rg_replay() sees that the game has come to the
 *     check in the file, uses the file up, draws the screen, and lets
 *     readchar() read from the player.
 *
 * Checking a record goes the same way as far as score(), or the end of
 * its keys, where rg_verdict() says how it came out and exits.
 */

#include <curses.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <limits.h>
#include "mach_dep.h"
#include "rogue.h"

extern char version[], *realloc();
extern unsigned short *seed48();

/*
 * The file.  A saved game and a record have the same form.  All of it
 * is encrypted by encwrite(), in one piece:
 *
 *	the version, and the null that ends it
 *	keys format dungeon lines cols erase kill wizard password
 *	    opt0 opt1 opt2 opt3 opt4 opt5 opt6 class restores check
 *	how flags score monster level
 *	name
 *	the keys, to the end of the file
 *
 * The line that starts with "keys" is how the game started:
 *
 *	format		KEYS_FORMAT; a file with any other is refused
 *	dungeon		the dungeon number, which the random numbers
 *			start from
 *	lines cols	the size of the screen the game used: 23 or 24
 *			lines, and from 75 to 85 columns
 *	erase kill	the characters get_str() takes to rub out a
 *			character or the line, as the terminal had them
 *	wizard		1 if the game started as the wizard's
 *	password	1 if the wizard's password was given with ^P in
 *			the game: the keys hold only a Y or an N for
 *			whether it was right
 *	opt0 ... opt6	terse, flush, jump, step, askme, pickup and
 *			overlay, each 0 or 1
 *	class		the class of character the options asked for, or
 *			-1 if the player was to be asked
 *	restores	how many times the game has been restored
 *	check		what rg_state() makes of the game after its last
 *			key, in hex
 *
 * The line after it says whether the game is still to be played, or how
 * it ended:
 *
 *	play 0 0 0 level		a saved game
 *	score flags score monster level	a record: the game was scored,
 *					and this is what score() was
 *					given
 *
 * A game restored from a file with wizard or password set needs the
 * wizard's password again.  The check of a saved game takes in the map;
 * that of a record does not.
 *
 * The encryption is 1986's and its key is in the source, so it hides
 * nothing from whoever means to write a file.  It is the checking of
 * the head, the playing of the keys and the check they must come to
 * that a file is held to.
 */
#define KEYS_FORMAT	1		/* the version of the format */
#define HEADROOM	1024		/* more than the head of a file takes */
#define MAXKEYS		(16L * 1024 * 1024)	/* most keys a game may hold */

/*
 * Keys holds every key of the game so far, in order: those of the file
 * it was restored from, if any, and then those read from the player.
 * While a file is being played back, Played of its Nplay keys have been
 * given to the game, and Pfd is the file, still open; Pfd is -1 at any
 * other time.
 */
static char *Keys;			/* every key the game has read */
static long Nkeys, Keyroom;		/* how many, and room for how many:
					   -1 when no more can be kept */
static long Nplay, Played;		/* how many to play back, and played */
static unsigned long Check;		/* the check in the file read */
static char *Pfile;			/* the name of the file played back */
static int Pfd = -1;			/* and the file itself */
static time_t Pmtime;			/* when it was written */
static char *Pscore;			/* the file the scores were to go in
					   when its keys began */
static long Safe_n = -1;		/* keys it had when it last waited for
					   a command: -1 if it never has */
static unsigned long Safe_check;	/* and the check of the game then */
static long Restores;			/* times the game has been restored */
static bool Verifying;			/* the file read is a record to check */
static bool Paused;			/* the keys being read are not kept */
static unsigned short Prand[3];		/* the random numbers when they began */
static char Phuh[LINELEN];		/* and the last message */
static bool Atcmd;			/* the key asked for is a command */
static bool Pass_ok;			/* the wizard's password was given when
					   the file was restored */

/*
 * How the game in the file read ended, when the file is a record: what
 * score() was given, and the level
 */
static struct {
    int e_flags, e_monst, e_level;
    unsigned long e_amount;
} End;

#ifndef O_NOFOLLOW
#define O_NOFOLLOW	0
#endif

/*
 * The options, which a saved game keeps as they were when the game
 * started: the ones that are on or off, and then the class of character
 */
static bool *Bopts[] = {
    &terse, &fight_flush, &jump, &slow_invent, &askme, &auto_pickup,
    &menu_overlay
};
#define NBOPTS	(sizeof Bopts / sizeof Bopts[0])
#define NOPTS	(NBOPTS + 1)

#define GETOPT(i)	((i) < NBOPTS ? (int) *Bopts[i] : char_type)
#define SETOPT(i, v)	((i) < NBOPTS ? (*Bopts[i] = (v) != 0) : (char_type = (v)))

/*
 * How the game started: noted by rg_start() in a new game, and read from
 * the file by rg_load() in one restored.  It is written at the head of
 * every file the game makes.
 */
static struct {
    bool s_started;			/* how the game started is noted */
    long s_dnum;
    int s_lines, s_cols, s_erase, s_kill, s_wizard, s_pass;
    int s_opt[NOPTS];
    char s_name[LINELEN];
} Start;				/* how the game started */

static char *rd_str();
static rg_put(), rg_verdict(), rg_ok_str(), rg_setopts(), rg_getrand();

#undef erasechar			/* the terminal's own */
#undef killchar

/*
 * rg_start:
 *	Note how the game started: the dungeon number, the size of the
 *	screen, the terminal's erase and kill characters, whether it is
 *	the wizard's, the options and the name.  A game played back has
 *	to be started the same way to come out the same, so these go at
 *	the head of every file.  rg_replay() calls this at each key and
 *	it does its work at the first, when ROGUEOPTS and the terminal
 *	have been gone by and nothing has yet been typed: the first key
 *	a game reads is the class of the character, unless the options
 *	have chosen one.
 */
rg_start()
{
    register int i;

    if (Start.s_started)
	return;
    Start.s_started = TRUE;
    Start.s_dnum = dnum;
    Start.s_lines = lines;
    Start.s_cols = cols;
    Start.s_erase = (unsigned char) erasechar();
    Start.s_kill = (unsigned char) killchar();
    Start.s_wizard = wizard;
    for (i = 0; i < NOPTS; i++)
	Start.s_opt[i] = GETOPT(i);
    strcpy(Start.s_name, whoami);
}

/*
 * rg_getrand:
 *	Say where the random numbers have got to.  rnd() takes them from
 *	lrand48(), which keeps its place in 48 bits of its own, and
 *	seed48() is the only way to those: it sets them, and says what
 *	they were.  So set them, and then set them back.
 */
static
rg_getrand(xi)
unsigned short xi[3];
{
    register unsigned short *old;
    static unsigned short zero[3];

    old = seed48(zero);
    xi[0] = old[0];
    xi[1] = old[1];
    xi[2] = old[2];
    seed48(xi);
}

/*
 * The daemons and fuses, as daemon.c keeps them: it has no header to
 * take this from.  rg_state() goes by what each slot holds and how long
 * it has to go, not by its function or its argument, which can be
 * somewhere else in memory in each run of the game.
 */
#define NDAEMONS	10		/* MAXDAEMONS in daemon.c */
#define NFUSES		20		/* MAXFUSES in daemon.c */
extern struct delayed_action {
    int d_type;
    int (*d_func)();
    long d_arg;
    int d_time;
} d_list[], f_list[];

/*
 * rg_state:
 *	Work out a number from what the game is like now, to tell it
 *	from a game that went another way.  It is the check kept in a
 *	file: worked out when the game is saved or ends, and again when
 *	the file has been played back, where it has to come out the
 *	same.
 *
 *	It takes in the random numbers, which every chance taken has
 *	moved on; where the hero is and what he is like; what he
 *	carries, and which kinds of things he knows or has named; the
 *	monsters, the objects and the traps on the level; the daemons
 *	and fuses waiting; and with map, the level as it is and as he
 *	has seen it, which the game keeps in two windows and nowhere
 *	else.  Addresses are left out, as they differ from run to run,
 *	and so are the top line and the status lines, which can change
 *	between a key being read and its being acted on.
 *
 *	A game that has ended is worked out without the map.  Its last
 *	screen is not the map, and a tombstone has the year on it, which
 *	will not be the same when the game is checked.
 *
 *	Reading a window moves its cursor, and the game is to go on as
 *	if nothing had been worked out, so the cursors are put back.
 */
unsigned long
rg_state(map)
bool map;
{
    register unsigned long h = 5381;
    register struct linked_list *ip;
    register struct thing *tp;
    register struct object *op;
    register char *sp;
    register int i, y, x;
    int oy, ox;
    unsigned short xi[3];

#define MIX(v)	(h = (h * 33) ^ (unsigned long) (v))
#define MIXS(s)	for (sp = (s); sp != NULL && *sp != '\0'; sp++) MIX(*sp)
#define MIXO(op) (MIX((op)->o_type), MIX((op)->o_which), MIX((op)->o_count), \
		MIX((op)->o_hplus), MIX((op)->o_dplus), MIX((op)->o_ac), \
		MIX((op)->o_flags))
    rg_getrand(xi);
    MIX(xi[0]); MIX(xi[1]); MIX(xi[2]);
    MIX(hero.y); MIX(hero.x); MIX(level); MIX(max_level); MIX(levtype);
    MIX(purse); MIX(food_left); MIX(hungry_state); MIX(inpack); MIX(turns);
    MIX(daytime); MIX(ntraps); MIX(spell_power); MIX(pray_time);
    MIX(chant_time); MIX(quest_item); MIX(trader);
    MIX(player.t_ctype); MIX(player.t_no_move); MIX(player.t_action);
    MIX(pstats.s_str); MIX(pstats.s_intel); MIX(pstats.s_wisdom);
    MIX(pstats.s_dext); MIX(pstats.s_const); MIX(pstats.s_charisma);
    MIX(pstats.s_exp); MIX(pstats.s_lvl); MIX(pstats.s_arm);
    MIX(pstats.s_hpt); MIX(pstats.s_pack); MIX(pstats.s_carry);
    MIX(max_stats.s_hpt); MIX(max_stats.s_str);
    for (i = 0; i < 16; i++)
	MIX(player.t_flags[i]);
    for (ip = mlist; ip != NULL; ip = next(ip))
    {
	tp = THINGPTR(ip);
	MIX(tp->t_index); MIX(tp->t_pos.y); MIX(tp->t_pos.x);
	MIX(tp->t_stats.s_hpt); MIX(tp->t_no_move); MIX(tp->t_action);
	for (i = 0; i < 16; i++)
	    MIX(tp->t_flags[i]);
    }
    for (ip = lvl_obj; ip != NULL; ip = next(ip))
    {
	op = OBJPTR(ip);
	MIXO(op);
	MIX(op->o_pos.y); MIX(op->o_pos.x);
    }
    for (ip = pack; ip != NULL; ip = next(ip))
    {
	op = OBJPTR(ip);
	MIXO(op);
	for (i = 0; i < MARKLEN && op->o_mark[i] != '\0'; i++)
	    MIX(op->o_mark[i]);
    }
    for (i = 0; i < MAXSCROLLS; i++)
    {
	MIX(s_know[i]);
	MIXS(s_guess[i]);
    }
    for (i = 0; i < MAXPOTIONS; i++)
    {
	MIX(p_know[i]);
	MIXS(p_guess[i]);
    }
    for (i = 0; i < MAXRINGS; i++)
    {
	MIX(r_know[i]);
	MIXS(r_guess[i]);
    }
    for (i = 0; i < MAXSTICKS; i++)
    {
	MIX(ws_know[i]);
	MIXS(ws_guess[i]);
    }
    for (i = 0; i < MAXMM; i++)
    {
	MIX(m_know[i]);
	MIXS(m_guess[i]);
    }
    for (i = 0; i < ntraps && i < MAXTRAPS; i++)
    {
	MIX(traps[i].tr_type); MIX(traps[i].tr_pos.y);
	MIX(traps[i].tr_pos.x); MIX(traps[i].tr_flags);
    }
    for (i = 0; i < NDAEMONS; i++)
    {
	MIX(d_list[i].d_type); MIX(d_list[i].d_time);
    }
    for (i = 0; i < NFUSES; i++)
    {
	MIX(f_list[i].d_type); MIX(f_list[i].d_time);
    }
    if (map)
    {
	getyx(stdscr, oy, ox);
	for (y = 1; y < lines - 2; y++)
	    for (x = 0; x < cols; x++)
		MIX(mvwinch(stdscr, y, x) & A_CHARTEXT);
	wmove(stdscr, oy, ox);
	getyx(cw, oy, ox);
	for (y = 1; y < lines - 2; y++)
	    for (x = 0; x < cols; x++)
		MIX(mvwinch(cw, y, x) & A_CHARTEXT);
	wmove(cw, oy, ox);
    }
    return h & 0xffffffffUL;
}

/*
 * rg_key:
 *	Keep a key that readchar() has read from the player as the next
 *	key of the game.  A key read between rg_pause() and rg_unpause()
 *	is not kept.
 *
 *	The room for keys is doubled as it runs out, up to MAXKEYS.  When
 *	no more is to be had, or the game has MAXKEYS keys, Keyroom
 *	becomes -1: no more keys are kept, and the game can no longer be
 *	saved or recorded.  rg_load() takes no file with more keys than
 *	that.
 */
rg_key(c)
char c;
{
    register char *kp;
    register long room;

    if (Keyroom < 0 || Paused)
	return;
    if (Nkeys >= Keyroom)
    {
	room = Keyroom > 0 ? Keyroom * 2 : 4096;
	if (room > MAXKEYS)
	    room = MAXKEYS;
	if (Nkeys >= MAXKEYS || (kp = realloc(Keys, room)) == NULL)
	{
	    Keyroom = -1;
	    return;
	}
	Keys = kp;
	Keyroom = room;
    }
    Keys[Nkeys++] = c;
}

/*
 * rg_safe:
 *	command() is about to read a command.  That is the one place a
 *	game is saved from, so note how many keys it has had, and work
 *	out its check.
 *
 *	An S saves the game as it was here, without the S or a count
 *	typed before it.  So does the end of the input, wherever it
 *	comes: if that is in the middle of a command, at a question or a
 *	--More--, the keys of the command it cuts short are left out.  A
 *	game that is given back is then waiting for a command, with on
 *	the screen what was there when it waited before.
 *
 *	Nothing is noted while a file is played back: rg_replay() notes
 *	where the file ends as it hands the game over, which it does only
 *	for a key asked for from here.
 */
rg_safe()
{
    Atcmd = TRUE;
    if (rg_playing() || Keyroom < 0)
	return;
    Safe_n = Nkeys;
    Safe_check = rg_state(TRUE);
}

/*
 * rg_refuse:
 *	Give up on a saved game that is being played back: leave curses,
 *	say why, and exit with 1.  The file is left as it was.
 */
rg_refuse(why)
char *why;
{
    endwin();
    printf("%s\n", why);
    exit(1);
}

/*
 * rg_playing:
 *	Is a file being played back?  It is from rg_play() until
 *	rg_replay() has given the game its last key, found it to be the
 *	game saved, and handed it to the player.  The rest of the game
 *	asks, so as to leave the world alone meanwhile: main() keeps the
 *	dungeon number and playit() the options that the file gave,
 *	shell() starts no shell, save_game() refuses, and rg_wrefresh()
 *	draws nothing.  auto_save(), fatal() and byebye() ask too, and
 *	give up on a file that a signal or an exit stops while it is
 *	being played back, so that a record is never taken for good
 *	because its check was cut short.
 */
rg_playing()
{
    return Pfd >= 0;
}

/*
 * rg_saveable:
 *	Is there a game to save?  There is once the game has waited for
 *	a command, unless it has had more keys than could be kept or is
 *	still being played back.  auto_save() asks before it opens the
 *	file to save in, so that a game which cannot be saved does not
 *	take the place of one that was.
 */
rg_saveable()
{
    return !rg_playing() && Keyroom >= 0 && Safe_n >= 0;
}

/*
 * rg_checking:
 *	Is the file that was read a record to check, and not a game to go
 *	on with?  restore() asks.  A saved game is removed as it is given
 *	back, and so may have only one name; a record is kept, and may
 *	have as many names as it likes.
 */
rg_checking()
{
    return Verifying;
}

/*
 * rg_pause, rg_unpause:
 *	Leave the keys read between the two out of the game's keys, and
 *	keep keys in their place.  This is for keys that must not be in a
 *	file, as the wizard's password, or that a game played back cannot
 *	be taken through again, as the questions of a save.  What is kept
 *	in their place has to bring a game played back to where the keys
 *	left out brought this one.
 *
 *	A game played back takes no chances between the two, as it reads
 *	none of those keys, so the random numbers are put back where they
 *	were, and the two games go on with the same chances.  Nor does a
 *	game played back show the questions asked between the two, so the
 *	last message, which ^R shows again, is put back as well.
 */
rg_pause()
{
    Paused = TRUE;
    rg_getrand(Prand);
    strcpy(Phuh, huh);
}

rg_unpause(keys)
char *keys;
{
    Paused = FALSE;
    seed48(Prand);
    strcpy(huh, Phuh);
    while (*keys != '\0')
	rg_key(*keys++);
}

#ifdef WIZARD
/*
 * rg_passwd:
 *	The ^P command asks for the wizard's password here, and is told
 *	whether it was right.  passwd() reads it as before.  The password
 *	must never be in a file, so the keys it is typed with are left
 *	out and a Y or an N is kept in their place.
 *
 *	A game being played back does not ask: it takes the Y or the N
 *	from its keys.  A Y makes it the wizard's only if the password
 *	was given again when the file was restored, which rg_load() saw
 *	to.  If it was not, the game is refused there, so that a file
 *	cannot make a wizard of whoever restores it.
 */
rg_passwd()
{
    register bool ok;

    if (Played < Nplay)
    {
	if (readchar() != 'Y')
	    return FALSE;
	if (!Pass_ok)
	    rg_refuse("Sorry, saved game needs the wizard's password.");
	return TRUE;
    }
    rg_pause();
    ok = passwd();
    rg_unpause(ok ? "Y" : "N");
    if (ok)
	Start.s_pass = TRUE;
    return ok;
}
#endif

/*
 * rg_erasechar, rg_killchar:
 *	The characters get_str() takes to rub out a character or the
 *	line.  rogue.h sends erasechar() and killchar() here.  They are
 *	the terminal's as the game started, kept in the file, so that
 *	what was typed at a prompt comes out the same when it is played
 *	back on a terminal set otherwise.
 */
rg_erasechar()
{
    return Start.s_started ? (char) Start.s_erase : erasechar();
}

rg_killchar()
{
    return Start.s_started ? (char) Start.s_kill : killchar();
}

/*
 * rg_replay:
 *	readchar() calls this before it reads a key.  While a file is
 *	being played back, put its next key in *cp and return TRUE.
 *	Return FALSE at any other time, for readchar() to read from the
 *	player.
 *
 *	The game asking for a key after the last one is where the file
 *	was written, and where it is settled.  A record was scored before
 *	its keys ran out, where rg_result() gave its verdict: one that
 *	comes here instead does not end as its file says.  A saved game
 *	has to be waiting for a command, as it was when it was saved, and
 *	to have come to the check in its file, or it is refused as out
 *	of date.  Then the file is removed, unless the game is the
 *	wizard's, so that it cannot be restored a second time, as in
 *	1986; where its keys end is noted as the place to save the game
 *	from; the names of the file to save in and of the score file are
 *	put back; the screen is drawn, for the first time, with the name
 *	of the file on the top line; and the game is the player's.
 */
rg_replay(cp)
char *cp;
{
    register int x, y;
    register char *sp;
    char buf[LINELEN];

    rg_start();
    if (Pfd < 0)
	return FALSE;
    if (Played < Nplay)
    {
	*cp = Keys[Played++];
	Atcmd = FALSE;
	return TRUE;
    }
    if (Verifying)		/* its keys are gone, and it was not scored */
	rg_verdict(FALSE);
    Nplay = Played = 0;
    if (!Atcmd || rg_state(TRUE) != Check)
	rg_refuse("Sorry, saved game is out of date.");
    Safe_n = Nkeys;		/* a game saved now is the one in the file */
    Safe_check = Check;
    if (!wizard)
	if (unlink(Pfile) < 0)
	    rg_refuse("Cannot unlink file");
    close(Pfd);
    Pfd = -1;
    /*
     * The keys may have named another file to save the game in, or
     * another score file.  It goes on with the names it had when they
     * began, as restore() gave it the name of the file in 1986.
     */
    strcpy(file_name, Pfile);
    strcpy(score_file, Pscore);
    if (Restores < 1000000000L)
	Restores++;
    /*
     * Show which file it was on the top line, but not as a message:
     * the game goes on exactly as it was when it was saved, with any
     * message it was showing then still the one it has.  The window
     * the line is written in draws the top of the map as well, so
     * give it the map as it is now.
     */
    for (x = 0; x < cols - 28 && Pfile[x] != '\0'; x++)
	buf[x] = Pfile[x] < ' ' || Pfile[x] > '~' ? '?' : Pfile[x];
    buf[x] = '\0';
    getyx(msgw, y, x);
    overwrite(cw, msgw);
    sp = ctime(&Pmtime);
    mvwprintw(msgw, 0, 0, "%s: %.24s", buf, sp == NULL ? "" : sp);
    wclrtoeol(msgw);
    wmove(msgw, y, x);
    clearok(curscr, TRUE);
    touchwin(cw);
    wrefresh(cw);
    wrefresh(msgw);
    wrefresh(cw);		/* leave the cursor on the hero */
    return FALSE;
}

/*
 * save_game:
 *	Implement the "save game" command.  The game to be saved is the
 *	one that last waited for a command, as rg_safe() noted it.  Have
 *	save_it() in save.c ask where to save and write the file.  Return
 *	TRUE if the game was saved, for command() to end it.
 */
bool
save_game()
{
    /*
     * A saved game never holds a save of its own: its keys stop at the
     * S that saved it.  One that asks for a save was not written by
     * the game.
     */
    if (rg_playing())
	rg_refuse("Sorry, saved game is damaged.");
    if (Keyroom < 0)
    {
	msg("This game has gone on too long to be saved.");
	return FALSE;
    }
    /*
     * The S, a count typed before it and the keys of the save itself
     * are left out of the game.  If no save is made, a space takes
     * their place: the command that does nothing and takes no time, as
     * that S did.
     */
    Nkeys = Safe_n;
    rg_pause();
    if (save_it())
	return TRUE;
    if (mpos != 0)
    {
	/*
	 * A save that failed has said why on the top line.  Have that
	 * read before the game goes on.  Left there, it would make the
	 * game's next message wait for a space, and a game played back
	 * has no such line and does not wait.
	 */
	wmove(msgw, 0, mpos);
	waddstr(msgw, morestr);
	wrefresh(msgw);
	wait_for(' ');
	msg("");
    }
    rg_unpause(" ");
    return FALSE;
}

/*
 * rg_put:
 *	Write the game to the file fd: the version and its null, the
 *	line on how the game started with check at its end, the line on
 *	how it ended, from how, flags, amount, monst and the level, the
 *	name and the keys.  A saved game and a record are both written
 *	here.  It all goes out through encwrite() in one piece, so that
 *	encread() can take it back the same way.  Return FALSE if the
 *	name is one that could not be read back, there is no memory to
 *	put the file together in, or it could not all be written.
 */
static
rg_put(fd, check, how, flags, amount, monst)
int fd, flags, monst;
unsigned long check, amount;
char *how;
{
    register char *rec, *rp;
    register unsigned int len;
    register bool ok;

    if (!rg_ok_str(Start.s_name)
	|| (rec = malloc((unsigned int) (HEADROOM + Nkeys))) == NULL)
	return FALSE;
    strcpy(rec, version);
    rp = rec + strlen(version) + 1;
    snprintf(rp, HEADROOM - (rp - rec), "keys %d %ld %d %d %d %d %d %d %d %d %d %d %d %d %d %d %ld %lx\n%s %d %lu %d %d\n%s\n",
	KEYS_FORMAT, Start.s_dnum, Start.s_lines, Start.s_cols,
	Start.s_erase, Start.s_kill, Start.s_wizard, Start.s_pass,
	Start.s_opt[0], Start.s_opt[1], Start.s_opt[2], Start.s_opt[3],
	Start.s_opt[4], Start.s_opt[5], Start.s_opt[6], Start.s_opt[7],
	Restores, check, how, flags, amount, monst, level,
	Start.s_name);
    rp += strlen(rp);
    if (Nkeys > 0)
	memcpy(rp, Keys, Nkeys);
    len = rp + Nkeys - rec;
    ok = encwrite(rec, len, fd) == len;
    free(rec);
    return ok;
}

/*
 * rg_save:
 *	Write the game to the file fd as a saved game: the game as it was
 *	when it last waited for a command, with the check rg_safe()
 *	worked out there.  This is called for an S, and by auto_save() at
 *	the end of the input, which may have come in the middle of a
 *	command: the keys of that command are dropped.  Return FALSE if
 *	there is no game to save, or it could not be written.
 */
rg_save(fd)
int fd;
{
    if (!rg_saveable())
	return FALSE;
    Nkeys = Safe_n;
    return rg_put(fd, Safe_check, "play", 0, (unsigned long) 0, 0);
}

/*
 * rg_load:
 *	Read a saved game or a record from inf: size bytes, from the
 *	version on, which restore() has found to be this game's.
 *
 *	Anyone may have written the file, so nothing in it is used until
 *	it has been looked at: how long it is, every number in its head
 *	and the range that number has to lie in, and the name, which has
 *	to be one the game could have had.  A file that fails is refused
 *	as damaged.
 *
 *	The record of a wizard's game is not played: say so, and exit
 *	with 2.  A wizard's saved game needs the wizard's password again,
 *	asked for here unless rogue "" has asked already, and a build
 *	that has no wizard refuses it.  A game saved on a screen bigger
 *	than this terminal is refused, but not a record, as checking one
 *	draws nothing.
 *
 *	When all is well, how the game started is in Start, how it ended
 *	in End, its check in Check and its keys in Keys, for rg_play() to
 *	set going.  Return FALSE, having said why, if the file cannot be
 *	played.
 */
rg_load(inf, size)
int inf;
long size;
{
    register char *data, *keys;
    int form, n;
    long got;
    register int i;
    bool bad;
    char how[LINELEN], hbuf[LINELEN];
#ifdef TIOCGWINSZ
    struct winsize ws;
#endif

    if (size > MAXKEYS + 4096 || size < (long) strlen(version) + 1
	|| (data = malloc((unsigned int) size + 1)) == NULL)
    {
	printf("Sorry, saved game is damaged.\n");
	return FALSE;
    }
    got = encread(data, (unsigned int) size, inf);
    data[got < 0 ? 0 : got] = '\0';
    n = -1;
    keys = data + strlen(version) + 1;
    if (got != size
	|| sscanf(keys, "keys %9d %18ld %9d %9d %9d %9d %9d %9d"
		" %9d %9d %9d %9d %9d %9d %9d %9d %18ld %8lx%n",
	    &form, &Start.s_dnum, &Start.s_lines, &Start.s_cols,
	    &Start.s_erase, &Start.s_kill, &Start.s_wizard, &Start.s_pass,
	    &Start.s_opt[0], &Start.s_opt[1], &Start.s_opt[2],
	    &Start.s_opt[3], &Start.s_opt[4], &Start.s_opt[5],
	    &Start.s_opt[6], &Start.s_opt[7], &Restores, &Check, &n) != 18
	|| n < 0 || keys[n] != '\n' || form != KEYS_FORMAT
	|| Start.s_dnum < INT_MIN || Start.s_dnum > INT_MAX
	|| Start.s_lines < 23 || Start.s_lines > 24
	|| Start.s_cols < 75 || Start.s_cols > 85
	|| Start.s_erase < 0 || Start.s_erase > 255
	|| Start.s_kill < 0 || Start.s_kill > 255
	|| (Start.s_wizard & ~1) != 0 || (Start.s_pass & ~1) != 0
	|| Start.s_opt[NBOPTS] < -1 || Start.s_opt[NBOPTS] > NUM_CHARTYPES - 2
	|| Restores < 0 || Restores > 1000000000L
	|| (keys = rd_str(keys + n + 1, data + got, hbuf)) == NULL
	|| sscanf(hbuf, "%79s %9d %18lu %9d %9d", how, &End.e_flags,
	    &End.e_amount, &End.e_monst, &End.e_level) != 5
	|| (strcmp(how, "play") != 0 && strcmp(how, "score") != 0)
	|| (keys = rd_str(keys, data + got, Start.s_name)) == NULL
	|| !rg_ok_str(Start.s_name)
	|| data + got - keys > MAXKEYS)
    {
	printf("Sorry, saved game is damaged.\n");
	return FALSE;
    }
    for (bad = FALSE, i = 0; i < NBOPTS; i++)
	if ((Start.s_opt[i] & ~1) != 0)
	    bad = TRUE;
    if (bad)
    {
	printf("Sorry, saved game is damaged.\n");
	return FALSE;
    }
    Verifying = strcmp(how, "score") == 0;
    if (Verifying && (Start.s_wizard || Start.s_pass))
    {
	printf("The game was played by a wizard, and is not checked.\n");
	exit(2);
    }
    if (Start.s_wizard || Start.s_pass)
    {
#ifdef WIZARD
	char *pw, *crypt(), *getpass();

	/* a wizard started with rogue "" has given it already */
	Pass_ok = wizard || ((pw = getpass("Wizard's password: ")) != NULL
	    && (pw = crypt(pw, "mT")) != NULL && strcmp(PASSWD, pw) == 0);
	if (Start.s_wizard && !Pass_ok)
	{
	    printf("Sorry, saved game needs the wizard's password.\n");
	    return FALSE;
	}
#else
	printf("Sorry, saved game is a wizard's.\n");
	return FALSE;
#endif
    }
    wizard = Start.s_wizard;		/* as the game started */
#ifdef TIOCGWINSZ
    if (!Verifying && isatty(1) && ioctl(1, TIOCGWINSZ, &ws) == 0
	&& ws.ws_row != 0
	&& (ws.ws_row < Start.s_lines || ws.ws_col < Start.s_cols))
    {
	printf("Cannot restart the game on a smaller screen.\n");
	return FALSE;
    }
#endif
    Nplay = data + got - keys;
    memmove(data, keys, Nplay);
    Keys = data;
    Keyroom = Nplay;
    Nkeys = Nplay;
    Played = 0;
    return TRUE;
}

/*
 * rg_play:
 *	Set going the file that rg_load() read.  Give the game the
 *	dungeon number, the options, the name and the size of screen it
 *	started with, and note the file, which rg_replay() will use up
 *	and name on the top line, and the score file, which the game is
 *	to have again when its keys have been played.  Then return to
 *	restore(), and so to main(), which goes on as for a new game and
 *	makes the same dungeon; from there readchar() gets its keys from
 *	rg_replay().  Return FALSE if there is no memory for the names.
 */
rg_play(file, inf, mtime)
char *file;
int inf;
time_t mtime;
{
    char buf[32];

    dnum = Start.s_dnum;
    rg_setopts();
    sprintf(buf, "%d", Start.s_lines);
    setenv("LINES", buf, 1);
    sprintf(buf, "%d", Start.s_cols);
    setenv("COLUMNS", buf, 1);
    if ((Pfile = strdup(file)) == NULL
	|| (Pscore = strdup(score_file)) == NULL)
    {
	printf("Sorry, saved game is damaged.\n");
	return FALSE;
    }
    Pfd = inf;
    Pmtime = mtime;
    Start.s_started = TRUE;
    return TRUE;
}

/*
 * rg_setopts:
 *	Give the game the options and the name it started with.
 *	rg_play() does so before the dungeon is made.  playit() does not
 *	go by ROGUEOPTS again for a game that is being played back, so
 *	they stay as they are set here until its keys change them.
 */
static
rg_setopts()
{
    register int i;

    for (i = 0; i < NOPTS; i++)
	SETOPT(i, Start.s_opt[i]);
    strcpy(whoami, Start.s_name);
}

/*
 * rg_ok_str:
 *	Can this name be kept in a file and read back?  It can if it
 *	fits in whoami[] and has nothing in it that a terminal would not
 *	print, the end of a line least of all, since the name is a line
 *	of the file's head.  A file with anything else was not written by
 *	the game.
 */
static
rg_ok_str(s)
register char *s;
{
    register char *sp;

    for (sp = s; *sp != '\0'; sp++)
	if ((unsigned char) *sp < ' ' || *sp == 0177)
	    return FALSE;
    return sp - s < LINELEN;
}

/*
 * rd_str:
 *	Copy the line at p in the head of a file, without its newline,
 *	into buf, which holds LINELEN.  end is where what was read from
 *	the file ends.  Return where the next line starts, or NULL if
 *	this one has no end or does not fit.
 */
static char *
rd_str(p, end, buf)
register char *p;
char *end, *buf;
{
    register char *bp = buf;

    for (; p < end && *p != '\n'; p++)
	if (bp < buf + LINELEN - 1)
	    *bp++ = *p;
	else
	    return NULL;
    if (p >= end)
	return NULL;
    *bp = '\0';
    return p + 1;
}

/*
 * rg_verdict:
 *	The game being checked has ended, or its keys have.  Say whether
 *	it ended as its file says, and exit: with 0 if it did, and 1 if
 *	it did not.  That is all that checking a record comes to: the
 *	game scores nothing and records nothing, and the file is kept.
 *
 *	What the file says of how the game ended is printed, for whoever
 *	is checking to go by.  So is how many times it says the game was
 *	restored, which cannot be checked.
 *
 *	The verdict starts a line of its own.  main() has greeted the
 *	player by the name in the file, which can be the words of a
 *	verdict, and has ended no line since.
 */
static
rg_verdict(ok)
bool ok;
{
    char *killname();

    endwin();
    printf("\n");
    if (!ok)
    {
	printf("Sorry, the game does not end as its file says.\n");
	exit(1);
    }
    printf("The game ends as its file says: ");
    switch (End.e_flags)
    {
	case KILLED:
	    printf("killed by %s", killname(End.e_monst));
	    break;
	case CHICKEN:
	    printf("quit");
	    break;
	case WINNER:
	    printf("a total winner");
    }
    printf(" on level %d with a score of %lu.\n", End.e_level, End.e_amount);
    if (Restores != 0)
	printf("The file says it was restored %ld time%s.\n", Restores,
	    Restores == 1 ? "" : "s");
    exit(0);
}

/*
 * rg_result:
 *	score() is about to record a game that ended with a score of
 *	amount in the way flags says, killed by monst.  It comes here too
 *	when it only shows the scores or takes one from another machine,
 *	with flags below 0, and there is nothing to do then.
 *
 *	A record being checked gets its verdict: the game has to end as
 *	its file says, with the same numbers, when all its keys have been
 *	played, on the same level and with the same check.  A saved game
 *	never holds its own end, since a game that is over is not saved.
 *	One that comes here while it is still being played back was not
 *	written by the game, and is refused before anything is scored.
 *
 *	Any other game is written to the file ROGUE_RECORD names, if it
 *	names one, for its score to be checked by restoring that file.
 *	It is written as a saved game is, but says "score", with what
 *	score() was given, where a saved game says "play".  The file is
 *	made for the player alone, and has to be a plain file of the
 *	player's own that is not a link: not a pipe, which would wait for
 *	a reader, nor anything another can have put there, nor a file
 *	with another name as well, which would be written over under
 *	that name too, nor the score file, which it would empty.  One
 *	that cannot be written whole is removed, and so is one that was
 *	made here and then not written.  A game with more keys than
 *	could be kept is not recorded, nor is one that was ended by a
 *	fault, which bugkill() scores as killed by a bug: there is no
 *	telling that a fault comes again at the same place.  Return FALSE
 *	if a record was asked for and none was made, for score() to say
 *	so.
 */
rg_result(amount, flags, monst)
unsigned long amount;
int flags;
short monst;
{
    register char *path;
    register int fd;
    bool made;
    struct stat sb, scb;

    if (flags < 0 || !Start.s_started)	/* only showing the scores */
	return TRUE;
    if (Verifying)
	rg_verdict(End.e_flags == flags && End.e_amount == amount
	    && End.e_monst == monst && monst != D_SIGNAL && Played == Nplay
	    && End.e_level == level && rg_state(FALSE) == Check);
    if (rg_playing())		/* no saved game holds its own end */
	rg_refuse("Sorry, saved game is damaged.");
    if ((path = getenv("ROGUE_RECORD")) == NULL || *path == '\0')
	return TRUE;
    if (Keyroom < 0 || monst == D_SIGNAL)
	return FALSE;
    made = lstat(path, &sb) < 0;	/* there is no such file yet */
    if ((fd = open(path, O_WRONLY|O_CREAT|O_NONBLOCK|O_NOFOLLOW, 0600)) < 0)
	return FALSE;
    if (fstat(fd, &sb) < 0 || (sb.st_mode & S_IFMT) != S_IFREG
	|| sb.st_uid != getuid() || sb.st_nlink != 1
	|| (stat(score_file, &scb) == 0 && scb.st_dev == sb.st_dev
	    && scb.st_ino == sb.st_ino)
	|| ftruncate(fd, 0L) < 0)
    {
	close(fd);
	if (made)
	    unlink(path);
	return FALSE;
    }
    if (!rg_put(fd, rg_state(FALSE), "score", flags, amount, (int) monst)
	|| close(fd) < 0)
    {
	unlink(path);
	return FALSE;
    }
    return TRUE;
}

/*
 * rg_space:
 *	Wait for a space once the game is over, as showpack() does at
 *	the end of each page of the pack and total_winner() does under
 *	its banner.  readchar() would have auto_save() end the game when
 *	its input is gone, before score() had recorded it.  Here the end
 *	of the input ends the wait, as a space does.  The space is not
 *	one of the game's keys, so a game played back does not wait.
 */
rg_space()
{
    char c;

    do
	errno = 0;
    while (!rg_playing()
	&& (read(0, &c, 1) == 1 ? c != ' ' : errno == EINTR));
}

/*
 * rg_wrefresh:
 *	Bring a window up to date on the screen, unless a file is being
 *	played back.  rogue.h sends refresh() and wrefresh() here, and
 *	draw() with them.  A game played back goes through every screen
 *	it went through before, and none of them is drawn: rg_replay()
 *	draws the screen once, when the game is handed to the player.
 */
#undef wrefresh
rg_wrefresh(win)
WINDOW *win;
{
    return rg_playing() ? OK : wrefresh(win);
}

/*
 * __asan_default_options:
 *	The address sanitizer's settings when nothing else gives them; in
 *	a build without it nothing calls this.  The game never gives back
 *	what it has when it exits, so do not report that as storage lost.
 */
const char *
__asan_default_options()
{
    return "detect_leaks=0";
}
