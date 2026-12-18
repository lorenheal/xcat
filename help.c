#include "help.h"
#include "xcat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <stdbool.h>
#include <execinfo.h>
#include <ctype.h>
#include <stdarg.h>
#include <string.h>
#include <getopt.h>

#define OPT_HAS_ARG (true)
#define OPT_NO_ARG (false)


extern unsigned int debug_mask;

unsigned int error_count = 0; /* shared with main() */

void help(char *progname, const char *optstring, char *helptext) /* def */
	{
	printf("Usage:\n%s ", progname);
	getopthelp(optstring);
	printf("%s\n", helptext);
	}

void nhelp(const char *progname, const Option *opttable)
{
    char *optstring = NULL;
    printf("Usage:\n%s ", progname);
    optstring = buildOptString(opttable);
    getopthelp(optstring);
    if (optstring) free(optstring);
	for (const Option *o = opttable; o && o->flag; o++)
		{
		char optstr[128];
		if (o->flag[0] && o->longname && o->longname[0])
			snprintf(optstr, sizeof optstr, "-%s, --%s", o->flag, o->longname);
		else if (o->longname && o->longname[0])
			snprintf(optstr, sizeof optstr, "    --%s", o->longname);
		else
			snprintf(optstr, sizeof optstr, "-%s", o->flag);

		if (o->arg[0])
			printf("  %-20s %-8s  %s\n", optstr, o->arg, o->func);
		else
			printf("  %-28s  %s\n", optstr, o->func);
		}
    debug_usage();
}

/*
* getopthelp - decode and display getopt(3) options
* -- optstring is a string of getopt(3) options
* --
*/

void
getopthelp(const char *optstring) /* def */
	{
	int i;
	int grouping = false;
	char *s, c;
	s = strdup(optstring);
	if(DEBUG(DBG_GETOPT)) printf("optstring: %s\n",s);
	for(i = 0; (c = s[i]) != 0; i++)
		{
		if(isalpha(c))
			{
			if(s[i+1] == ':')
				{
				if(grouping)
					{
					printf("] ");
					grouping = false;
					}
				printf("-%c arg ", c);
				}
			else
				{
				if(!grouping)
					{
					printf("-[");
					grouping = true;
					}
				printf("%c", c);
				}
			}
		else
			{
			if(grouping) printf("] ");
			grouping = false;
			}
		}
	if(grouping)
		{
		printf("] ");
		grouping = false;
		}
	printf("[args ...]\n");
	free(s);
	}


/************************************************************
 * getopttablesize()
 * 	Takes an Option *table
 * 	Returns the number  of entries
 *
 ************************************************************/

int
getopttablesize(const Option *table) /* def */
	{
	int ret = 0;
	if(table)
		{
		while(table[ret].flag != NULL)
			ret++;
		}
	return(ret);
	}

char *debug_optstring(void) /* def */
	{
	char *s = malloc(DBG_NBITS + 1);
	if(s) memset(s, 0, DBG_NBITS+1);
	int i = 0;
	for (const struct dbgopt *d = dbgopts; d->letter; d++)
		s[i++] = d->letter;
	s[i] = '\0';
	return s;
	}

/*
* buildOptstring - turn a help table into a string for getopt(3)
*
*/
char *buildOptString(const Option *opttable)
	{
	int i, options;
	char *s, *ret;
	if (!opttable)
		{
		diagnose(DIAG_FATAL, DBG_GETOPT, "bOS", 0, 0, "Null opttable");
		return NULL; /* never reached */
		}
	options = getopttablesize(opttable);
	ret = malloc(2 * options + 1);
	if (!ret)
		{
		diagnose(DIAG_FATAL, DBG_GETOPT, "bOS", 0, 0, "malloc failure");
		return NULL; /* never reached */
		}
	s = ret;
	for (i = 0; opttable[i].flag != NULL; i++)
		{
		if (!opttable[i].flag[0]) continue;  /* long-only: skip, s unchanged */
		*s++ = opttable[i].flag[0];
		if (opttable[i].arg[0]) *s++ = ':';  /* ← also fixes the : bug */
		}
	*s = '\0';
	return ret;
	}

	/*
	* struct option 
	*	{
	*	const char *name;
	*	int         has_arg;
	*	int        *flag;
	*	int         val;
	*	};
	*/
struct option *buildLongOptions(const Option *table, int *nlong, int max_val)
{
	int next = 256;
    int n = getopttablesize(table);
    struct option *lo = xmalloc((n + 1) * sizeof *lo);
    for (int i = 0; i < n; i++) {
        lo[i].name = (table[i].longname && table[i].longname[0]) 
				? table[i].longname : NULL;
        lo[i].has_arg = table[i].arg[0] ? required_argument : no_argument;
        lo[i].val = table[i].flag[0] ? (unsigned char)table[i].flag[0]
                                     : next;  
	   if (!table[i].flag[0]) 
	   		{
            if (next >= max_val)
                diagnose(DIAG_FATAL,DBG_GETOPT,"bot",0,0,
					"opttable: too many long-only entries" );
            next++;
        	}
    }
    lo[n] = (struct option) { NULL, 0, NULL, 0 };
    *nlong = n;
    return lo;
}   

unsigned setdebug(const char *options) /* def */
	{
	unsigned ret = debug_mask;
	if (!options) return ret;
	for (const char *p = options; *p; p++)
		{
		const struct dbgopt *d = dbgopts;
		for (; d->letter; d++)
			if (d->letter == *p)
				{
				ret |= d->bit;
				break;
				}
		if (!d->letter)            /* unknown letter */
			{
			diagnose(DIAG_WARNING,DBG_GETOPT, "hsd", 0,0, "Unknown debug area '%c'\n", *p);
			debug_usage();
			}
		}
	return ret;
	}

void debug_usage(void) /* def */
	{
	fputs("debug areas:", stderr);
	for (const struct dbgopt *d = dbgopts; d->letter; d++)
		fprintf(stderr, " %c=%s", d->letter, d->help);
	fputc('\n', stderr);
	}


static const char *area_letters(unsigned area, char *buf, int n)
	{
	int i = 0;
	for (const struct dbgopt *d = dbgopts; d->letter && i < n - 1; d++)
		if (area & d->bit)
			buf[i++] = d->letter;
	buf[i] = '\0';
	return buf;
	}


/*
* diagnose(severity, area, where, line, col, fmt, \ldots)
* - errors always print and increment a count; debug prints only if the area bit is set.
* - where is a unique informal code: module initial, the first letters of function name
* - yyerror and the runtime “undefined” paths call it.
* - main returns non-zero if the count is non-zero. One exit point.
* - Optional: print the offending line with a caret.
*/
/* enum severity { DIAG_FATAL, DIAG_ERROR, DIAG_WARNING, DIAG_DEBUG};*/
/* diagnose may read members directly; it must not fail */

void diagnose(enum severity sev, unsigned area, const char *where,
              int line, int col, const char *fmt, ...)
	{
	(void)col;
	FILE *out = (sev == DIAG_DEBUG) ? stdout : stderr;
	int should_print = 0, should_count = 0, should_exit = 0, exit_code = 0;
	char letters[8];
	/**/
	switch (sev)
		{
		case DIAG_DEBUG:
			should_print = DEBUG(area);
			break;
		case DIAG_WARNING:
			should_print = 1;
			break;
		case DIAG_ERROR:
			should_print = 1;
			should_count = 1;
			break;
		case DIAG_FATAL:
			should_print = 1;
			should_count = 1;
			should_exit = 1;
			/* exit_code = (area != DBG_OK) ? (int)area : 1; */
			exit_code = (area != 0) ? 1 : 0;
			break;
		default:
			break;
		}
	/**/
	if (should_print && fmt)
		{
		area_letters(area, letters, sizeof letters);
		fprintf(out, "[%s:%s] ", where ? where : "?", letters);
		if (line > 0)
			fprintf(out, "line %d: ", line);
		va_list ap;
		va_start(ap, fmt);
		vfprintf(out, fmt, ap);
		fputc('\n', out);
		va_end(ap);
		}
	if (should_count)
		error_count++;
	if (should_exit)
		exit(exit_code);
	}

void gen_test_bash(const char *progname, const Option *opttable)
{
    printf("#!/bin/bash\n# generated by %s --gen-tests\n", progname);
    printf("# fill in each TEST body; the harness handles exit codes\n\n");

    for (const Option *o = opttable; o->flag; o++)
    {
        if (!o->flag[0] && !(o->longname && o->longname[0]))
            continue;

        const char *shortf = o->flag[0] ? o->flag : NULL;
        const char *longf  = (o->longname && o->longname[0]) ? o->longname : NULL;

        printf("\n# --- %s ---\n", o->func ? o->func : "(unnamed)");

        if (o->arg[0])
        {
            /* option takes an argument: placeholder for the value */
            if (shortf)
                printf("test_%s() {\n", longf ? longf : shortf);
            else
                printf("test_%s() {\n", longf);
            if (shortf)
                printf("    %s -%s <ARG> </dev/null\n", progname, shortf);
            else
                printf("    %s --%s <ARG> </dev/null\n", progname, longf);
            printf("    # assert: $?\n");
            printf("}\n");
        }
        else
        {
            /* no-arg flag */
            if (shortf)
                printf("test_%s() {\n", longf ? longf : shortf);
            else
                printf("test_%s() {\n", longf);
            if (shortf)
                printf("    %s -%s </dev/null\n", progname, shortf);
            else
                printf("    %s --%s </dev/null\n", progname, longf);
            printf("    # assert: $?\n");
            printf("}\n");
        }
    }

    printf("\n# --- runner ---\n");
    printf("for t in $(grep '^test_' $0 | sed 's/() {//'); do\n");
    printf("    $t && echo \"PASS: $t\" || echo \"FAIL: $t\"\n");
    printf("done\n");
}   
