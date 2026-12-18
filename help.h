#ifndef HELP_INCLUDE
#define HELP_INCLUDE

#include <stddef.h>
 
extern unsigned int debug_mask;
extern unsigned int error_count;

enum severity
	{ DIAG_DEBUG, DIAG_NOTE, DIAG_WARNING, DIAG_ERROR, DIAG_FATAL };

#define DEBUG(X) ((X) & debug_mask)

/* the only list you edit */
#define DBG_AREAS(M) \
    M(OK,      'k', "OK") \
    M(APP,   'x', "App") \
    M(GETOPT,   'o', "getopt") \
    M(X11,   'x', "X11") \
    M(STDIO,    'i', "stdio") \
    M(VERBOSE,  'v', "verbose") 

struct dbgopt {
    char        letter;
    unsigned    bit;
    const char *help;
};

/* bit positions, in list order */
enum {
#define M(name, ch, help) DBG_##name##_BIT,
    DBG_AREAS(M)
#undef M
    DBG_NBITS
};

/* the constants call sites use */
#define DBG_OK       (0)
#define DBG_APP      (1u << DBG_APP_BIT)
#define DBG_GETOPT   (1u << DBG_GETOPT_BIT)
#define DBG_X11      (1u << DBG_X11_BIT)
#define DBG_STDIO    (1u << DBG_STDIO_BIT)
#define DBG_VERBOSE  (1u << DBG_VERBOSE_BIT)

/* the table, same list */
static const struct dbgopt dbgopts[] = {
#define M(name, ch, help) { ch, DBG_##name, help },
    DBG_AREAS(M)
#undef M
    { 0, 0, NULL }
};


typedef struct helpopt
	{ 
	const char *flag; 
	const char *longname;
	const char *arg; 
	const char *func; 
	}
	Option;

void help(char *, const char *, char *);
void nhelp(const char *, const Option *);
void getopthelp(const char *optstring);
int getopttablesize(const Option *opttable);
void gen_test_bash(const char *progname, const Option *opttable);


void diagnose(enum severity sev, unsigned area, const char *where, int line, int col, const char *fmt, ...);
unsigned int setdebug(const char *options);
char *debug_optstring(void);



void debug_usage(void);

char *buildOptString(const Option *);
struct option *buildLongOptions(const Option *table, int *nlong, int max);


#endif /* HELP_INCLUDE */
