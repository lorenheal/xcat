/* main.c — entry point, event loop, and shared helpers.
 * SPDX-License-Identifier: MIT
 */
#include "xcat.h"
#include "help.h"
#include "buffer.h"
#include "display.h"
#include "find.h"
#include "filepicker.h"
#include "clipboard.h"
#include "fileio.h"
#include "input.h"
#include "menu.h"
#include <fontconfig/fontconfig.h>
#include <locale.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <getopt.h>

const char *menu_label(int);
int menu_nitems(int i);

int table_self_test(const Option *opttable);


/* --- shared helpers (declared in xcat.h) --- */

void *xmalloc(size_t n)
{
	void *p = malloc(n ? n : 1);
	if (!p)
		die("out of memory", 2);
	return p;
}

void *xrealloc(void *p, size_t n)
{
	void *q = realloc(p, n ? n : 1);
	if (!q)
		die("out of memory", 2);
	return q;
}

int tty_msg(const char *msg)
{
	FILE *t = fopen("/dev/tty", "w");
	if (!t)
		return 0;
	fprintf(t, APP_NAME ": %s\n", msg);
	fflush(t);
	fclose(t);
	return 1;
}

void die(const char *msg, int code)
{
	if (!tty_msg(msg))
		fprintf(stderr, APP_NAME ": %s\n", msg);
	exit(code);
}

int x_io_error(Display *d)
{
	(void)d;
	if (!tty_msg("lost connection to the X server"))
		fprintf(stderr, APP_NAME ": lost connection to the X server\n");
	_exit(2);
}

void usage(void)
	{
	fprintf(stderr,
		"Like cat(1), concatenate the named files (or stdin if none are given;"
		"\"-\" means\n"
		"stdin) into a simple text editor. OK writes the buffer to stdout and exits 0.\n"
		"Cancel reports failure on the controlling terminal and exits 1.\n"
		"\n"
		"Keys: arrows, Home/End, PgUp/PgDn, Shift+arrows select,\n"
		"Ctrl+A select all, Ctrl+C/X/V clipboard, Ctrl+Z undo,\n"
		"Ctrl+F find, Ctrl+Enter or Ctrl+S accept, Esc cancel.\n");
	}

void accept(App *a)
	{
	if(!a)
		diagnose(DIAG_FATAL, DBG_APP,"accept",0,0,"NULL App structure");
	else
		{
		if (a->output_file)
			{
			if (fileio_save_to(a, a->output_file) != 0)
				die("cannot write output file", 2);
			}
		else
			{
			/* existing stdout write loop */
			size_t off = 0;
			while (off < a->len)
				{
				ssize_t n = write(STDOUT_FILENO, a->text + off, a->len - off);
				if (n < 0)
					{
					if (errno == EINTR) continue;
					die("write to stdout failed", 2);
					}
				off += (size_t)n;
				}
			}
		a->exit_kind = 0;
		}
	}

void cancel(App *a)
{
	if (!tty_msg("cancelled"))
		fprintf(stderr, APP_NAME ": cancelled\n");
	a->exit_kind = 1;
}
static size_t parse_size(const char *s)
{
    size_t v = strtoul(s, NULL, 10);
    char suf = s[strcspn(s, "KMGkmg")];
    if (suf == 'K' || suf == 'k') v <<= 10;
    else if (suf == 'M' || suf == 'm') v <<= 20;
    else if (suf == 'G' || suf == 'g') v <<= 30;
    return v ? v : (64u << 20);
}   

static void list_fonts(void)
	{
	FcInit();
	FcObjectSet *os = FcObjectSetBuild(FC_FAMILY, NULL);
	FcPattern *pat = FcPatternCreate();
	FcFontSet *fs = FcFontList(NULL, pat, os);
	printf("Available font families:\n");
	for (int i = 0; i < fs->nfont; i++)
		{
		FcChar8 *name;
		if (FcPatternGetString(fs->fonts[i], FC_FAMILY, 0, &name) == FcResultMatch)
			printf("  %s\n", (const char *)name);
		}
	FcFontSetDestroy(fs);
	FcObjectSetDestroy(os);
	FcPatternDestroy(pat);
	}

/* --- event loop --- */

static void run(App *a)
{
	int xfd = ConnectionNumber(a->dpy);
	int button1 = 0;
	a->exit_kind = -1;
	while (a->exit_kind < 0)
		{
		fd_set fds;
		struct timeval tv;
		int r;
		while (XPending(a->dpy))
			{
			XEvent ev;
			XNextEvent(a->dpy, &ev);
			if (XFilterEvent(&ev, None))
				continue;

			/* file picker is modal — route its events */
			if (fp_is_active(a))
				{
				if (ev.xany.window == fp_get_window())
					{
					switch (ev.type)
						{
						case Expose:
							if (ev.xexpose.count == 0)
								fp_draw(a);
							break;
						case KeyPress:
							fp_handle_key(a, &ev.xkey);
							break;
						case ButtonPress:
							fp_handle_button(a, &ev.xbutton);
							break;
						case ClientMessage:
							if ((Atom)ev.xclient.data.l[0] == a->xa_wm_del)
								fp_close(a);
							break;
						default:
							break;
						}
					continue;
					}
				/* swallow main-window events while picker is open */
				continue;
				}

			switch (ev.type)
				{
				case Expose:
					if (ev.xexpose.count == 0)
						disp_draw_all(a);
					break;
				case ConfigureNotify:
					if (ev.xconfigure.width != a->win_w || ev.xconfigure.height != a->win_h)
						{
						a->win_w = ev.xconfigure.width;
						a->win_h = ev.xconfigure.height;
						disp_draw_all(a);
						}
					break;
				case KeyPress:
					input_handle_key(a, &ev.xkey);
					if (a->exit_kind < 0)
						disp_draw_all(a);
					break;
				case ButtonPress:
					if (ev.xbutton.button == Button1)
						{
						int mx = ev.xbutton.x, my = ev.xbutton.y;

						/* menu bar hit? */
						if (my < MENU_H)
							{
							int i;
							for (i = 0; i < 3; i++)
								{
								int tx = menu_title_x(a, i);
								XGlyphInfo ext;
								XftTextExtentsUtf8(a->dpy, a->font,
								                   (FcChar8 *)menu_label(i),
								                   (int)strlen(menu_label(i)), &ext);
								if (mx >= tx - 4 && mx < tx + ext.xOff + 4)
									{
									if (a->menu_open == i)
										a->menu_open = -1;
									else
										{
										a->menu_open = i;
										a->menu_hot = -1;
										a->ctx_mode = 0;
										}
									disp_draw_all(a);
									break;
									}
								}
							if (a->menu_open < 0)
								disp_draw_all(a);
							break;
							}

						/* dropdown item hit? */
						if (a->menu_open >= 0)
							{
							menu_dropdown_geom(a);
							if (mx >= a->menu_drop_x && mx < a->menu_drop_x + a->menu_drop_w &&
							    my >= a->menu_drop_y && my < a->menu_drop_y + a->menu_drop_h)
								{
								int idx = (my - a->menu_drop_y - 3) / a->line_h;
								if (idx >= 0 && idx < menu_nitems(a->menu_open))
									menu_execute(a, a->menu_open, idx);
								else
									{
									a->ctx_mode = 0;
									a->menu_open = -1;
									}
								disp_draw_all(a);
								break;
								}
							a->menu_open = -1;
							a->menu_hot = -1;
							disp_draw_all(a);
							break;
							}

						if (input_in_rect(a->ok_r, mx, my))
							{
							accept(a);
							break;
							}
						if (input_in_rect(a->cancel_r, mx, my))
							{
							cancel(a);
							break;
							}
						button1 = 1;
						if (a->find_active && my >= a->text_y && my < a->text_y + a->text_h)
							find_close(a);
						input_place_click(a, mx, my,
						                  (ev.xbutton.state & ShiftMask) != 0);
						disp_draw_all(a);
						}
					else if (ev.xbutton.button == Button2)
						{
						clip_request_paste(a, XA_PRIMARY);
						}
					else if (ev.xbutton.button == Button3)
						{
						int mx = ev.xbutton.x, my = ev.xbutton.y;
						if (my >= a->text_y && my < a->text_y + a->text_h)
							{
							a->menu_open = 1;  /* Edit menu */
							a->menu_hot = -1;
							a->ctx_mode = 1;
							a->ctx_x = mx;
							a->ctx_y = my;
							menu_dropdown_geom(a);
							if (a->ctx_x + a->menu_drop_w > a->win_w)
								a->ctx_x = a->win_w - a->menu_drop_w;
							if (a->ctx_y + a->menu_drop_h > a->win_h)
								a->ctx_y = my - a->menu_drop_h;
							disp_draw_all(a);
							}
						break;
						}
					else if (ev.xbutton.button == Button4)
						{
						input_scroll_by(a, (ev.xbutton.state & ShiftMask) ? 0 : -3);
						if (ev.xbutton.state & ShiftMask)
							a->xoff = a->xoff > 48 ? a->xoff - 48 : 0;
						disp_draw_all(a);
						}
					else if (ev.xbutton.button == Button5)
						{
						input_scroll_by(a, (ev.xbutton.state & ShiftMask) ? 0 : 3);
						if (ev.xbutton.state & ShiftMask)
							a->xoff += 48;
						disp_draw_all(a);
						}
					break;
				case MotionNotify:
					if (button1)
						{
						input_place_click(a, ev.xmotion.x, ev.xmotion.y, 1);
						disp_draw_all(a);
						}
					else
						{
						int o1 = input_in_rect(a->ok_r, ev.xmotion.x, ev.xmotion.y);
						int o2 = input_in_rect(a->cancel_r, ev.xmotion.x, ev.xmotion.y);
						if (o1 != a->hot_ok || o2 != a->hot_cancel)
							{
							a->hot_ok = o1;
							a->hot_cancel = o2;
							disp_draw_all(a);
							}
						if (a->menu_open >= 0)
							{
							int idx = -1;
							menu_dropdown_geom(a);
							if (ev.xmotion.x >= a->menu_drop_x &&
							    ev.xmotion.x < a->menu_drop_x + a->menu_drop_w &&
							    ev.xmotion.y >= a->menu_drop_y &&
							    ev.xmotion.y < a->menu_drop_y + a->menu_drop_h)
								{
								idx = (ev.xmotion.y - a->menu_drop_y - 3) / a->line_h;
								if (idx >= menu_nitems(a->menu_open))
									idx = -1;
								}
							if (idx != a->menu_hot)
								{
								a->menu_hot = idx;
								disp_draw_all(a);
								}
							}
						}
					break;
				case ButtonRelease:
					if (ev.xbutton.button == Button1)
						button1 = 0;
					break;
				case SelectionRequest:
					clip_handle_selection_request(a, &ev.xselectionrequest);
					break;
				case SelectionNotify:
					clip_handle_selection_notify(a, &ev.xselection);
					if (a->exit_kind < 0)
						disp_draw_all(a);
					break;
				case SelectionClear:
					a->own_clip = 0;
					break;
				case FocusIn:
					if (a->ic)
						XSetICFocus(a->ic);
					a->caret_on = 1;
					disp_draw_all(a);
					break;
				case FocusOut:
					if (a->ic)
						XUnsetICFocus(a->ic);
					break;
				case ClientMessage:
					if ((Atom)ev.xclient.data.l[0] == a->xa_wm_del)
						cancel(a);
					break;
				default:
					break;
				}
			}
		if (a->exit_kind >= 0)
			break;
		FD_ZERO(&fds);
		FD_SET(xfd, &fds);
		tv.tv_sec = 0;
		tv.tv_usec = 450000;
		r = select(xfd + 1, &fds, NULL, NULL, &tv);
		if (r < 0 && errno == EINTR)
			continue;
		if (r == 0)
			{
			a->caret_on = !a->caret_on;
			disp_draw_all(a);
			}
		}
}

/* --- main --- */

    
unsigned int debug_mask = 0;

extern unsigned int error_count; /* shared with main() */

/* keep these ordered by the table below, 
* just the empty first field entries 
*/

enum {
	OPT_LIST_FONTS=256, 
	OPT_TITLE, 
	OPT_ALLOW_DEV, 
	OPT_VERSION, 
	OPT_TIMEOUT,
	OPT_GEN_TESTS,
/* And keep OPT_END at the end; functions check it for EOF. */
	OPT_END
	};

static const Option opttable[] = {
    { "o", "outfile",          "filename", "output file instead of stdout" },
    { "h", "help",             "",         "display this help" },
    { "q", "headless",         "",         "bypass editor, passthrough" },
    { "n", "number",           "",         "number all output lines" },
    { "b", "number-nonblank",  "",         "number nonempty output lines" },
    { "v", "show-nonprinting", "",         "use ^ and M- notation" },
	{ "e", "show-ends",        "",         "equivalent to -vE" },
	{ "E", "show-ends",        "",         "display $ at end of each line" },
	{ "t", "show-tabs",        "",         "equivalent to -vT" },
	{ "T", "show-tabs",        "",         "display TAB as ^I" },
    { "s", "squeeze-blank",    "",         "suppress repeated empty lines" },
    { "A", "show-all",         "",         "equivalent to -vET" },
	{ "m", "max-size",         "SIZE",     "max buffer size (K, M, G suffixes)" },
    { "f", "font",             "font",     "Xft font to use:'monospace:size=13'" },
    { "g", "geometry",         "WxH",      "window size" },
	{ "",  "list-fonts",       "",         "list available fonts and exit" },
    { "",  "title",            "title",    "window title" },
	{ "",  "allow-devices",    "",         "permit reading from device files" },
    { "",  "version",          "",         "output version" },
	{ "",  "timeout",          "SECS",     "max seconds to wait for input EOF" },
    { "", "gen-tests",        "",         "generate bash test skeleton" },
    { "u", "",                 "",         "ignored (POSIX cat(1) compat)" },
    { NULL, NULL, NULL, NULL }
};

int main(int argc, char **argv)
{
    int opt, i, nlong = 0;
	int ret = 0;
    int title_set = 0;
    char **files = NULL;
    int nfiles = 0;
    App a;

    memset(&a, 0, sizeof a);
    a.menu_open = -1;
    a.menu_hot = -1;
    a.win_w = 760;
    a.win_h = 520;
    a.char_w = 8;
    a.line_h = 16;
    a.ascent = 12;
    a.caret_on = 1;
    a.title = "xcat";
    a.font_name = "monospace:size=13";
    a.exit_kind = -1;

    setlocale(LC_ALL, "");
    XSetLocaleModifiers("");
	char *optstring = buildOptString(opttable);
    struct option *long_opts = buildLongOptions(opttable, &nlong, OPT_END);

    while ((opt = getopt_long(argc, argv, optstring, long_opts, NULL)) != -1)
        switch (opt)
        {
        case 'o':
			a.output_file = optarg;
			continue;
        case 'f':
            a.font_name = optarg;
            continue;
        case 'g':
            {
            int w, h;
            if (sscanf(optarg, "%dx%d", &w, &h) == 2 && w >= 200 && h >= 160)
                {
                a.win_w = w;
                a.win_h = h;
                }
            else
                die("bad geometry, want WIDTHxHEIGHT", 2);
            continue;
            }
			case OPT_LIST_FONTS:
				list_fonts();
				continue;
        case OPT_TITLE:
            a.title = optarg;
            title_set = 1;
            continue;
		case 'q':
            a.headless = 1;
            continue;
        case OPT_VERSION:
            fprintf(stderr, APP_NAME " 0.1\n");
            return 0;
        /* cat display flags — set editor rendering hints */
        case 'n': a.show_linenos = 1;              continue;
        case 'b': a.show_linenos = 2;              continue;  /* skip blanks */
		case 'e': a.show_nonprinting = 1; a.show_ends = 1;   continue;
		case 'E': a.show_ends = 1;                 continue;
		case 't': a.show_nonprinting = 1; a.show_tabs = 1;     continue;
		case 'T': a.show_tabs = 1;                 continue;
        case 'v': a.show_nonprinting = 1;          continue;
        case 'A': a.show_ends = 1; a.show_tabs = 1;
                  a.show_nonprinting = 1;          continue;
        /* cat transform — applied to buffer on load */
        case 's': a.squeeze_blank = 1;             continue;
		case 'm': a.max_size = parse_size(optarg);  continue;
        /* accepted, ignored */
        case 'u':
            continue;
        case OPT_GEN_TESTS: gen_test_bash(APP_NAME, opttable);
			ret = table_self_test(opttable);
			a.headless = 1;
            break;
        case 'h':
			nhelp(APP_NAME, opttable), 
			usage(); 
            a.headless = 1;
			ret=1;
			break;
        default:
            usage();
            a.headless = 1;
            ret = 2;
			break; 
        }

    /* collect file arguments (getopt_long handles -- automatically) */
    for (i = optind; i < argc; i++)
        {
        files = xrealloc(files, (size_t)(nfiles + 1) * sizeof *files);
        files[nfiles++] = argv[i];
        }

    if (!title_set && nfiles == 1 && strcmp(files[0], "-") != 0)
        a.title = files[0];
    else if (!title_set && nfiles > 1)
        a.title = "xcat";

    for (i = 0; i < nfiles; i++)
        if (strcmp(files[i], "-") != 0)
            {
            a.first_file = files[i];
            break;
            }

    fileio_load_inputs(&a, nfiles, files);
    free(files);
	free(optstring);
	free(long_opts);
    buf_rebuild_lines(&a);
    a.cursor = 0;
    a.anchor = 0;
    a.pref_col = 0;
    a.top_line = 0;
    a.xoff = 0;

    /* apply -s as a buffer transform (undoable) */
    if (a.squeeze_blank)
        fileio_pipe_cmd(&a, "cat -s");

    /* headless: skip the editor entirely */
    if (a.headless)
        {
		/* silly GNU cat transformations */
		if (a.squeeze_blank)
			fileio_pipe_cmd(&a, "cat -s");
	    if (a.show_linenos || a.show_ends || a.show_tabs || a.show_nonprinting)
			cat_format(&a); 
        accept(&a);
        return 0;
        }

    /* try display; fall back to passthrough if unavailable */
    a.dpy = XOpenDisplay(NULL);
    if (!a.dpy)
        {
        tty_msg("no display, falling back to passthrough");
        accept(&a);
        return 0;
        }

    disp_open_ui(&a);
    disp_reveal_cursor(&a);
    run(&a);
    XCloseDisplay(a.dpy);
    return (a.exit_kind || ret) == 0 ? 0 : 1  ; 
}


/* self-test: run at startup or via a --self-test flag */
int table_self_test(const Option *opttable)
{
    int errors = 0;

    /* 1. no duplicate short flags */
    for (int i = 0; opttable[i].flag; i++)
        for (int j = i + 1; opttable[j].flag; j++)
            if (opttable[i].flag[0] && opttable[i].flag[0] == opttable[j].flag[0])
            {
                fprintf(stderr, "table: duplicate short flag '%c'\n",
                        opttable[i].flag[0]);
                errors++;
            }

    /* 2. no NULL longname in the middle (would truncate struct option) */
    for (int i = 0; opttable[i].flag; i++)
        if (!opttable[i].longname)
        {
            fprintf(stderr, "table: entry %d has NULL longname "
                    "(will truncate long-option array)\n", i);
            errors++;
        }

    /* 3. buildLongOptions: vals for long-only entries must be sequential from 256 */
    int nlong = 0;
    struct option *lo = buildLongOptions(opttable, &nlong, OPT_END);
    int expected = 256;
    for (int i = 0; i < nlong; i++)
    {
        if (!lo[i].name)
        {
            fprintf(stderr, "buildLongOptions: NULL name at index %d "
                    "(array truncated early)\n", i);
            errors++;
            break;
        }
        if (!opttable[i].flag[0])  /* long-only entry */
        {
            if (lo[i].val != expected)
            {
                fprintf(stderr, "buildLongOptions: %s got val %d, "
                        "expected %d (enum out of sync?)\n",
                        lo[i].name, lo[i].val, expected);
                errors++;
            }
            expected++;
        }
    }
    /* 4. terminator present */
    if (lo[nlong].name != NULL)
    {
        fprintf(stderr, "buildLongOptions: missing NULL terminator\n");
        errors++;
    }
    free(lo);

    /* 5. buildOptString: every short flag in the table must appear in the string */
    char *os = buildOptString(opttable);
    for (int i = 0; opttable[i].flag; i++)
    {
        if (!opttable[i].flag[0]) continue;
        char search[3] = { opttable[i].flag[0], 0, 0 };
        if (!strstr(os, search))
        {
            fprintf(stderr, "buildOptString: '%c' missing from \"%s\"\n",
                    opttable[i].flag[0], os);
            errors++;
        }
    }
    free(os);

    return errors;
}
