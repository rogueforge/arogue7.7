/*

 *      Copyright (c) 1984, 1985 AT&T
 *      All Rights Reserved

 *      THIS IS UNPUBLISHED PROPRIETARY SOURCE 
 *      CODE OF AT&T.
 *      The copyright notice above does not 
 *      evidence any actual or intended
 *      publication of such source code.

 */
/*
 * save and restore routines
 *
 */

#include "curses.h"
#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>
#include <errno.h>
#include "rogue.h"
#include <fcntl.h>
#include "mach_dep.h"
#ifdef PC7300
#include "sys/window.h"
extern struct uwdata wdata;
#endif

#if u370 || uts
#define ENCREAD(b,n,fd) read(fd,b,n)
#define ENCWRITE(b,n,fd) write(fd,b,n)
#endif
#ifndef ENCREAD
#define ENCREAD encread
#define ENCWRITE encwrite
#endif

typedef struct stat STAT;

extern char version[], encstr[], *strerror();
/* extern bool _endwin; */

STAT sbuf;

/*
 * ask where to save the game, and save it
 */
bool
save_it()
{
    register int savefd;
    register int c;
    char buf[MAXPATH], oname[MAXPATH];

    /*
     * get file name
     */
    mpos = 0;
    if (file_name[0] != '\0')
    {
	msg("Save file (%s)? ", file_name);
	do
	{
	    c = readchar();
	    if (c == ESCAPE)
	    {
		msg("");
		return(0);
	    }
	} while (c != 'n' && c != 'N' && c != 'y' && c != 'Y');
	mpos = 0;
	if (c == 'y' || c == 'Y')
	{
	    msg("File name: %s", file_name);
	    strcpy(buf, file_name);
	    goto gotfile;
	}
    }

    do
    {
	msg("File name: ");
	mpos = 0;
	buf[0] = '\0';
	if (get_str(buf, msgw) == QUIT)
	{
	    msg("");
	    return FALSE;
	}
	if (buf[0] == '~' && strlen(home) + strlen(buf) < MAXPATH)
	{
	    strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
	    strcpy(buf, home);		/* a file in the home directory */
	    strcat(buf, prbuf);
	}
gotfile:
	if (stat(buf, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	    unlink(buf);
	if ((savefd = open(buf, O_WRONLY|O_CREAT|O_EXCL, 0400)) < 0)
	    msg(strerror(errno));	/* fake perror() */
    } while (savefd < 0);

    /*
     * write out encrpyted file (after a stat)
     */
    strcpy(oname, file_name);
    strcpy(file_name, buf);
    if (save_file(savefd) == FALSE) {
	msg("Cannot create save file.");
	unlink(file_name);
	strcpy(file_name, oname);
	return(FALSE);
    }
    else return(TRUE);
}

/*
 * automatically save a file.  This is used at the end of the input,
 * which is where a hangup leads
 */
auto_save(sig)
int sig;
{
    register int savefd;
    register int i;

    for (i = 0; i < NSIG; i++)
	signal(i, SIG_IGN);
    if (rg_playing())		/* a file being played back is cut short */
	rg_refuse("Sorry, saved game was not played back.");
    if (sig == 0 && rg_saveable()	&&	/* only the end of input saves */
	file_name[0] != '\0'	&& 
	pstats.s_hpt > 0)
    {
	if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	    unlink(file_name);
	savefd = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400);
	if (savefd >= 0 && !save_file(savefd))
	    unlink(file_name);
    }
    endwin();
#ifdef PC7300
    endhardwin();
#endif
    exit(1);
}

/*
 * write the saved game on the file
 */
bool
save_file(savefd)
register int savefd;
{
#ifdef notdef
    register unsigned num_to_write, num_written;
#else
    register bool ok;
#endif

    wmove(cw, lines-1, 0);
    draw(cw);
    lseek(savefd, 0L, 0);
#ifdef notdef
    fstat(savefd, &sbuf);
    num_to_write = (char *) sbrk(0) - version;
    num_written = ENCWRITE(version, num_to_write, savefd);
    close(savefd);
    if (num_to_write == num_written) return(TRUE);
    else return(FALSE);
#else
    ok = rg_save(savefd);
    return (close(savefd) == 0 && ok);
#endif
}

restore(file, envp)
register char *file;
char **envp;
{
    register int inf;
    extern char **environ;
    char buf[LINELEN];
#ifdef notdef
    char *newterm;		/* For new terminal type */
    int oldcol, oldline;	/* Old number of columns and lines */
#endif
    STAT sbuf2;

    if (strcmp(file, "-r") == 0)
	file = file_name;
    if ((inf = open(file, O_RDONLY|O_NONBLOCK)) < 0 || strlen(file) >= MAXPATH ||
	fstat(inf, &sbuf2) < 0)
    {
	perror(file);
	return FALSE;
    }

    fflush(stdout);
    if (ENCREAD(buf, strlen(version) + 1, inf) != strlen(version) + 1
	|| strcmp(buf, version) != 0)
    {
	printf("Sorry, saved game is out of date.\n");
	return FALSE;
    }

    fflush(stdout);
    lseek(inf, 0L, 0);
    if (!rg_load(inf, (long) sbuf2.st_size))
	return FALSE;
#ifdef notdef
    brk(version + sbuf2.st_size);
    ENCREAD(version, (unsigned int) sbuf2.st_size, inf);

    /*
     * Get the lines and columns from the previous game
     */
    oldcol = cols;
    oldline = lines;

    /*
     * Set the new terminal and make sure we aren't going to a smaller screen.
     */
#ifndef USG5_2
    /* Set columns and lines to 0 so that setterm() will reset the values */
    COLS = 0;
    LINES = 0;

    if ((newterm = getenv("TERM")) == NULL ||
	setterm(newterm) == ERR) {
	printf("Bad or missing terminal type.\n");
	return FALSE;
    }
#endif
/* 
 * this code should work but does not because of curses bug 
 * curses fails to turn echo off
 */
#if 0	
    if ((newterm = getenv("TERM")) == NULL) {
	printf("Bad or missing terminal type.\n");
	return FALSE;
    }
    restartterm(newterm, 1, 0);
#endif
    if (COLS < oldcol || LINES < oldline) {
	printf("Cannot restart the game on a smaller screen.\n");
	return FALSE;
    }
    cols = COLS;
    lines = LINES;
    if (cols > 85) cols = 85;
    if (lines > 24) lines = 24;
#endif

    /*
     * we do not close the file so that we will have a hold of the
     * inode for as long as possible
     */

#ifdef notdef
    if (!wizard) {
	if (sbuf2.st_ino != sbuf.st_ino || sbuf2.st_dev != sbuf.st_dev) {
	    printf("Sorry, saved game is not in the same file.\n");
	    return FALSE;
	}
#ifndef NOCHECKACCESS
	else if (sbuf2.st_ctime - sbuf.st_ctime > FUDGE_TIME) {
	    printf("Sorry, file has been touched.\n");
	    return FALSE;
	}
#endif
    }
    mpos = 0;
    mvwprintw(msgw, 0, 0, "%s: %s", file, ctime(&sbuf2.st_mtime));
#endif

    /*
     * defeat multiple restarting from the same place
     */
    if (!wizard && !rg_checking()) {
	if (sbuf2.st_nlink != 1 || (lstat(file, &sbuf) >= 0 &&
	    (sbuf.st_mode & S_IFMT) == S_IFLNK)) {
	    printf("Cannot restore from a linked file\n");
	    return FALSE;
	}
    }

    environ = envp;
    if (file != file_name)
	strcpy(file_name, file);
    return rg_play(file_name, inf, sbuf2.st_mtime);
}

#define ENCWBSIZ	1024
/*
 * perform an encrypted write
 */
encwrite(start, size, outf)
register char *start;
register unsigned size;
register int outf;
{
    register char *ep;
    register int i = 0;
    int	num_written = 0;
    auto char buf[ENCWBSIZ];

    ep = encstr;

    while (size--)
    {
	buf[i++] = *start++ ^ *ep++ ;
	if (*ep == '\0')
 	   ep = encstr;

	if (i == ENCWBSIZ || size == 0) {
	    if (write(outf, buf, (unsigned)i) < i) 
		 return(num_written);
	    else {
		num_written += i;
		i = 0;
	    }
	}
    }
    return(num_written);
}

/*
 * perform an encrypted read
 */
encread(start, size, inf)
register char *start;
register unsigned size;
register int inf;
{
    register char *ep;
    register int read_size, got = 0;

    for (read_size = 0; read_size < size; read_size += got)
	if ((got = read(inf, start + read_size, size - read_size)) <= 0)
	    break;
    if (got < 0 || read_size == 0)
	return got;

    ep = encstr;

    size = read_size;
    while (size--)
    {
	*start++ ^= *ep++;
	if (*ep == '\0')
	    ep = encstr;
    }
    return read_size;
}
