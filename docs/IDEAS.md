# Ideas on hold

Ideas that were discussed but not started. Each starts with a survey before any
code, as the AutoDoc format did.

## Binary size

The stripped AmigaOS 4 binary is about 270 KB (`-Os`, section garbage
collection, `-athread=native`). Most of it is probably libstdc++.

- Link with `-Wl,-Map=Man.map` and look at the largest contributors. Often a few
  calls pull in a lot, e.g. `std::to_string` may bring printf code; such calls
  can be replaced without changing the structure.
- `-athread=single` saves about 10 KB more. Man is single-threaded, so it should
  be safe, but the single-threaded libstdc++ is probably less used; test the
  whole of docs/TESTING.txt before switching.
- A C rewrite could get below 100 KB but would be harder to extend.

## Pager

Long entries scroll past; `Man Foo | More` pages them once the shell's pipe
character is set (`Set _pchar "|"`; without it Man gets `|` and `More` as
arguments and reports "wrong number of arguments"). More reads the pipe fine.

A built-in pager would work only when the output is a console and longer than
the window: ask the console for the window height, read single keys in raw mode
(space = page, Return = line, q = quit), and add a `NOPAGE` switch. Wait for
user feedback after a release.

## C library functions

No C library documentation is among the SDK AutoDocs. Convert the sources on the
host into AutoDoc-format files in a directory of their own, added to `DOCPATH`;
Man itself needs few changes. newlib's sources describe each function in
comments with FUNCTION/SYNOPSIS/DESCRIPTION/RETURNS sections (to be verified),
but the OS4 newlib differs from upstream. First survey what the SDK has, e.g.
`List SDK:Documentation ALL`, and decide between newlib and clib4.

C++ (e.g. the cppreference offline archive) would be much bigger: thousands of
HTML pages, `::` and names like `operator[]` in lookup, and an index of more
than 10,000 entries.

## AmigaOS structs, enums and defines

Read `SDK:include/include_h` directly with a light header scanner: `struct` and
`union` blocks with their comments, `typedef`s, `enum` members and `#define`
groups; skip `inline4/` and `proto/`. Tens of thousands of defines would need a
larger or sorted index. Start with a survey of the headers (copied locally, not
committed), then structs and typedefs, then defines and enums.

## Smaller items

- `usbsys.doc` and `z.doc` are UTF-8; a few characters show wrongly. Detect
  UTF-8 and convert to ISO-8859-1.
- Only the first directory of a multi-directory assign is read; further
  directories can be added to `DOCPATH`.
- The Ctrl-C check while indexing is untested on AmigaOS: indexing takes about
  20-200 ms. A slow volume and `Break <process> C` from another shell would test
  it.
