No search needed — everything is in the conversation. Here's the updated README:

```markdown
# xcat

A small cross-platform X11 program that sits in a Unix text pipeline, in the role of `cat`.

It concatenates its inputs, shows the text in a window, lets you edit it, then:

- **OK** (or Ctrl+Enter / Ctrl+S) writes the buffer to standard output and exits 0
- **Cancel** (or Esc, or closing the window) writes `xcat: cancelled` to the controlling terminal (`/dev/tty`, not the pipe) and exits 1

Nothing is written to stdout on cancel, so a downstream command does not see a partial result.

With no file arguments it reads standard input, and leaves the buffer empty if stdin is a terminal. File arguments are concatenated in order, like `cat`. A lone `-` means standard input at that point. An unreadable file is an error before the window opens.

## Build

```sh
# Debian/Ubuntu
sudo apt install build-essential libx11-dev libxft-dev pkg-config

# Fedora
sudo dnf install gcc libX11-devel libXft-devel pkgconf-pkg-config

make
sudo make install   # optional, installs to /usr/local/bin
```

The source is POSIX C99 plus Xlib and Xft. It builds on Linux, the BSDs, illumos/Solaris, and macOS with XQuartz (`/opt/X11`). It does not use Linux-only APIs. Under Wayland it runs through XWayland like any other X11 client.

## Use

```sh
echo 'fix me' | xcat | tee out.txt

# concatenate files, edit, then hand the result to the next stage
xcat a.txt b.txt | patch

# stdin in the middle, same as cat
xcat header.txt - footer.txt > out.txt

# with pipefail, Cancel fails the pipeline
set -o pipefail
generate-report | xcat > report.txt
```

If there are no file arguments and stdin is a terminal, the buffer starts empty (so launching `xcat` does not swallow the keyboard). Otherwise the whole stream is read before the window opens. Input must be finite: do not use it as a coprocess that waits on `xcat`'s stdout before closing the pipe.

### Options

```
xcat [options] [file ...]
```

**xcat-specific:**

| Option | Description |
|--------|-------------|
| `-f font`, `--font font` | Xft font name, e.g. `DejaVu Sans Mono:size=14` |
| `-g WxH`, `--geometry WxH` | initial window size in pixels (min 200×160) |
| `--title title` | window title (default: first filename, or `xcat`) |
| `--headless` | bypass the editor; write input to stdout and exit (like `cat`) |
| `--version` | print version and exit |

**GNU cat-compatible (accepted for drop-in use):**

| Option | Description | Effect in xcat |
|--------|-------------|----------------|
| `-n`, `--number` | number all output lines | show line-number gutter |
| `-b`, `--number-nonblank` | number nonempty lines | gutter, skip blank lines |
| `-e` / `-E`, `--show-ends` | display `$` at end of each line | draw `$` at EOL |
| `-t` / `-T`, `--show-tabs` | display TAB as `^I` | draw `^I` for tabs |
| `-v`, `--show-nonprinting` | use `^` and `M-` notation | draw `^X` / `M-X` |
| `-A`, `--show-all` | equivalent to `-vET` | enables all three display flags |
| `-s`, `--squeeze-blank` | suppress repeated empty lines | applied to buffer on load (undoable) |
| `-u` | (historical, ignored by GNU cat) | accepted, ignored |

The display flags (`-n`, `-b`, `-e`, `-E`, `-t`, `-T`, `-v`, `-A`) are rendering hints only — they do not mutate the buffer. The `-s` flag is a content transform applied via the pipe mechanism (reversible with Ctrl+Z).

If no display is available (e.g. over SSH), `xcat` falls back to passthrough mode automatically: it writes the input to stdout and exits 0, with a note on the controlling terminal.

## Editing

- Type, Backspace, Delete, Enter, Tab
- Arrows, Home, End, Page Up/Down; Ctrl+Home/End move through the document
- Shift+arrows selects; drag with the mouse selects
- Ctrl+A select all, Ctrl+C copy, Ctrl+X cut, Ctrl+V paste
- Middle-click pastes PRIMARY
- Ctrl+K deletes to end of line
- Ctrl+Z undo
- Ctrl+F find
- Mouse wheel scrolls; Shift+wheel scrolls horizontally

The buffer is kept as bytes. Valid UTF-8 is edited a character at a time; a bad byte is one unit. OK writes those bytes unchanged, including a missing final newline.

### Pipe

The Edit → Pipe menu item (or the pipe bar) runs a shell command on the entire buffer or the current selection. The command's stdout replaces the buffer (or selection). The operation is undoable. This is the same mechanism used by `--squeeze-blank` on load.

## Exit status

| code | meaning                                      |
|------|----------------------------------------------|
| 0    | accepted, buffer written to stdout           |
| 1    | cancelled; message on the controlling terminal |
| 2    | could not open the display, read, or write   |
```

**Changes from the old README:**

| What | Why |
|------|-----|
| `-fn font` → `-f font`, `--font font` | `getopt_long` uses single-char short options |
| `-t title` → `--title title` | `-t` belongs to cat (`--show-tabs`) |
| Added `--headless` | new passthrough flag |
| Added `--version` | new flag |
| Added "GNU cat-compatible" table | documents the drop-in options and their editor effects |
| Added "no display" fallback note | documents the SSH/CI behavior |
| Added "Pipe" subsection | documents the existing feature (and its use by `-s`) |
| Added Ctrl+F to editing list | was missing |
| Removed the old `xcat [-t title] [-fn font] [-g WxH] [file ...]` synopsis | replaced by the options table |

