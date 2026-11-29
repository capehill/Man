# AutoDoc format and index notes

What the parser and the index assume, and why. The observations come from the
AmigaOS 4 SDK AutoDocs (171 files, 6.2 MB, about 2,900 entries). The SDK files
are not in this repository; `make -f makefile.macos test` checks against them
when they are copied to `AutoDocs/`.

## Layout

```
TABLE OF CONTENTS

exec.library/-copyright-
exec.library/AbortIO
...
^Lexec.library/AbortIO

   NAME
	AbortIO -- ...

   SYNOPSIS
   ...
^Lexpansion.library/pci_device/ReadConfigByte      expansion.library/pci_device/ReadConfigByte
```

## Quirks found in the SDK files

Entry boundaries

- The form feed (`0x0C`) starts the header line itself: `^Lexec.library/AbortIO`.
- Files often end with an empty block after the last form feed.
- `docky.doc` has no form feeds at all. Its entries start at column-0 lines whose
  name is in the table of contents.
- `bsdsocket.doc` contains all 92 entries twice, identically.

Header line

- `lib/name`, usually repeated at the right margin; `exec.doc` has no repeat.
- Long names: the repeat is truncated from the left and glued on without a space,
  e.g. `amigainput.library/AIN_SetDeviceParameterinput.library/AIN_SetDeviceParameter`.
- Three parts are an OS4 interface: `lib/interface/name`, e.g.
  `expansion.library/pci_device/...`, `exec.library/debug/...`, `i2c.resource/bus/...`.
- The library part is not always `.library`: `.device`, `.resource`, `.gadget`,
  `.image`, `.class`, `amiga.lib`, `libamiga.a`, or a bare `docky`, `mounter`.
- The six handler docs (`con-handler.doc` etc.) have no table of contents.
- `amissl.doc` lists a name in its table of contents that has no entry.

Entries

- Besides functions: device commands (`CMD_READ`), BOOPSI methods (`OM_ADDMEMBER`),
  object types (`ASOT_PORT`) and special entries `-name-` / `--name--`
  (`-copyright-`, `--background--`, `--datasheet--`, `-introduction-` ...).
- 86 names exist in several libraries (`CMD_READ`, `OpenDevice`, `AbortIO`,
  `BeginIO`, `OM_ADDMEMBER` ...), so ambiguous names are normal.

Sections

- Common headings: `NAME`, `FUNCTION`, `SYNOPSIS`, `SEE ALSO`, `INPUTS`, `RESULT(S)`,
  `NOTE(S)`, `BUGS`, `EXAMPLE(S)`, `TAGS`; rarer ones include `IO REQUEST`,
  `ERRORS`, `WARNING`, `METHODS`, `ATTRIBUTES`, `RETURNS`, `TEMPLATE`, `PREFACE`.
- `NAME` is indented by 3 (most), 4 or rarely 2 spaces. 98 % of other headings use
  the same indentation; capitalized lines at other indentations are code or text
  (`ENDIF`, `NULL`, `FIONREAD`).
- Body text can have the same indentation as headings (`con-handler.doc`).

SEE ALSO lines

- Forms: `AllocVec()` (most common), `AllocVec`, `dos.library/Open()`,
  `IDOS->Open()`, `intuition/OpenWindowTags()`, `console.device/function/OpenDevice`.
- Mixed with include files (`exec/io.h`, `<dos/dos.h>`), escape codes (`ESC[4m`),
  versions (`2.0`) and prose.

Encoding and line ends

- ISO-8859-1 in 18 files (mostly `0xA0`, `®`), UTF-8 in `usbsys.doc` and `z.doc`.
- 53 CRLF lines in `exec.doc` (the SetTaskAffinity entry), LF elsewhere.

## Parser rules (`src/autodoc.cpp`)

1. A trailing `\r` is ignored on every line.
2. If the first non-empty line is `TABLE OF CONTENTS`, the following lines are the
   table of contents. It ends at a line that starts with a form feed, is indented,
   has a second word (the repeat), or repeats a name already listed. It only helps
   rule 3 and the tests; it is not trusted.
3. A header line starts in column 0 and either starts with a form feed, or (only in
   files without form feeds) its first word contains `/` and is in the table of
   contents.
4. The glued repeat is removed from the first word: find the split where the tail
   (containing `/`) is a suffix of the head.
5. The name is split at `/`: first part library, last part name, a middle part the
   interface.
6. An entry runs to the next header or the end of the file. Empty entries and
   entries identical to an earlier one with the same name are skipped.
7. `-x-` and `--x--` are special: shown for `Man <library>`, never suggested.
8. A section heading has the same indentation as the entry's `NAME` heading (tabs
   expanded to 8) and only capitals, digits, spaces and `/()`. Without `NAME`, the
   first such line sets the indentation.
9. Text is shown as ISO-8859-1, the AmigaOS character set; tabs are expanded only
   when printing.

## Lookup

- A query is split into qualifiers and a name: `exec/AllocVec`,
  `exec.library/debug/StackTrace`, `IExec->AllocVec` (`IExec` becomes `Exec`).
  A qualifier matches the library with or without its suffix, or the interface.
  A trailing `()` is ignored.
- `SEARCH` terms are plain, case-insensitive text, because C code is full of
  AmigaDOS pattern characters (`#include`, `Foo()`, `a|b`, `*ptr`). A term is a
  pattern only if it contains `#?`; it is then wrapped as `#?(term)#?`.
- SEE ALSO references are split at commas and spaces; include files, quoted text
  and escape codes are skipped. An unqualified reference resolves to, in order:
  the same library and interface, the same library, the only match, the only
  `.library` match. Otherwise it stays unresolved (about 85 % resolve in the SDK
  AutoDocs; the rest is mostly prose).
- Resolved references are underlined (`ESC[4m` ... `ESC[24m`). The `See also:` line
  after the entry lists only references in another library or with an ambiguous
  name, i.e. those that cannot be opened by their plain name.

## Index (`src/index.cpp`)

Scanning all AutoDocs on every run would be too slow on older hardware, so entry
positions are kept in a text index: `Man:Man.index`, or `PROGDIR:Man.index`
without the assign (`PROGDIR:` may be unavailable for resident commands).

```
#MANINDEX 2
D	SDK:Documentation/AutoDocs
F	<id>	<size>	<stamp>	SDK:Documentation/AutoDocs/exec.doc
E	<file-id>	<offset>	<length>	exec.library/debug/StackTrace
```

- Fields are tab-separated; the last one may contain spaces. Library, interface
  and name are derived from the full name on load. The SDK index is about 140 KB.
- The version is raised whenever parsing changes what is indexed (version 2 drops
  the `bsdsocket.doc` duplicates), so old indexes are rebuilt automatically.
- The index is not trusted: every entry range must lie inside its file, otherwise
  the whole index is rebuilt. A shown entry must start with its name, otherwise
  the file has changed.
- Each run compares the size and date of the listed `.doc` files with the index
  and rereads only changed files. A directory that cannot be read keeps its old
  data. Linked files use the target's size and date. Duplicate directories and
  files (case-insensitive on AmigaOS) are skipped. Ctrl-C while indexing stops
  without saving.
- Saving writes `Man.index.tmp`, renames the old index to `Man.index.old`, renames
  the new one in and deletes the old one. `Rename()` works while another Man has the
  old index open; between the two renames there briefly is no index, which only
  makes a Man started at that moment rebuild it.
- Lookup is linear over about 3,000 entries; sorting and binary search can be added
  if it ever matters. A full `SEARCH` reads every file once and takes about a
  second on AmigaOS 4.

## AmigaOS notes (`src/platform_amiga.cpp`)

- DOS requesters are off while Man runs (`SetProcWindow(-1)`, restored on exit), so
  a missing `DOCPATH` volume is an error instead of an "insert volume" requester.
- The `Man:` assign is detected with `FindDosEntry()`, not `Lock()`.
- File handles, the directory context and `RDArgs` are released by RAII guards,
  also when `main()` catches `bad_alloc`. `ReadArgs()` is always matched by
  `FreeArgs()`, as dos.doc requires.
- The extended help is set through `RDA_ExtHelp` (`Man ?`, then `?`).
- Linking needs `-athread=native`.
