# Man

Shows AutoDoc entries in the AmigaOS 4 shell, like `man` on Unix.

Version 1.1, the first release. All AutoDocs in the AutoDoc directories are
indexed and searchable, and SEE ALSO references are resolved.
See [docs/FORMAT.md](docs/FORMAT.md) for the AutoDoc format quirks, parser
rules and the index format.

## Usage

```
Man NAME,LIB=LIBRARY/K,SECTION/K,SEARCH/K,LIST/S,FILES/S,REBUILD/S,NOCOLOR/S,DOCPATH/K
```

```
Man AllocVecTags
Man AllocVecTags SECTION=SYNOPSIS,RESULT
Man exec.library/debug/StackTrace
Man "IExec->AllocVec"          ; quotes needed, '>' redirects in the shell
Man #?Semaphore#?              ; AmigaDOS pattern, lists matches
Man OpenDevice LIB=exec        ; several devices document OpenDevice too
Man dos                        ; introduction entries, or the entry list
Man exec LIST                  ; all exec.library entries
Man FILES                      ; indexed AutoDoc files
Man SEARCH=MEMF_SHARED LIB=exec ; entries mentioning MEMF_SHARED
Man Alloc#? SEARCH=#?CLEAR LIST ; pattern search, names only
Man SEARCH=#include LIB=dos    ; plain text: #, (), | and * are literal
Man SEARCH="struct Task **"    ; quote the value only; ** is * in quotes
```

- Long entries can be paged with `Man AllocVecTags | More`. AmigaShell pipes
  need the pipe character set first: `Set _pchar "|"`, e.g. in
  `S:Shell-Startup`.
- `Man ?` shows the template; typing `?` again at the prompt shows help.
- Names are case-insensitive. A library or interface prefix narrows the search.
- `SECTION` takes a comma-separated list; plural and spaces are ignored
  (`result` matches `RESULTS`, `seealso` matches `SEE ALSO`).
- `DOCPATH` is a semicolon-separated list of AutoDoc directories, default
  `SDK:Documentation/AutoDocs`.
- `SEARCH` is plain, case-insensitive text; it is an AmigaDOS pattern only if it
  contains `#?`, e.g. `SEARCH=#?(MEMF_ANY|MEMF_CLEAR)`.
- SEE ALSO references found in the index are underlined. References to other
  libraries and ambiguous names are listed with their full names after the
  entry, ready to copy into the next command.
- The index is `Man:Man.index`, or `PROGDIR:Man.index` without a `Man:`
  assign. It is built on the first run and updated when AutoDoc files change;
  `REBUILD` builds it from scratch.
- Return codes: 0 found, 5 not found or ambiguous, 10 file error, 20 bad arguments.

## Installation

Man reads the SDK AutoDocs, so it lives in the SDK, in a directory of its own
where it also keeps its index. In the unpacked archive, run:

```
Execute Install-Man
```

The script copies Man to `SDK:Tools/Man`, adds the lines below to
`S:User-Startup` unless `Man:` is already assigned there, and builds the index.

To install by hand:

```
MakeDir SDK:Tools/Man
Copy Man SDK:Tools/Man/
```

Add to `S:User-Startup`, after the SDK's own lines so that `SDK:` exists:

```
;BEGIN Man
Assign Man: SDK:Tools/Man
Path Man: ADD
;END Man
```

The index (`Man.index`) is built on the first run. Reinstalling the SDK may
remove the directory; copy `Man` back and the index is rebuilt.

## Building

On AmigaOS 4 (newlib), or with an AmigaOS 4 cross compiler (`ppc-amigaos-g++`):

```
make -f makefile.amigaos4
```

On macOS or Linux, for development; `test` also checks against the real
AutoDocs if they are copied to `AutoDocs/` (not part of the repository):

```
make -f makefile.host
make -f makefile.host test
```

Unix shells treat `#`, `?` and `*` specially, so quote patterns there:
`./man-host '#?Semaphore#?'`.

## Design notes

- Everything that touches the OS is in `src/platform_amiga.cpp` (AmigaOS 4) and
  `src/platform_posix.cpp` (host). The parser, index, lookup and formatting are
  plain C++, so they are tested on the host against synthetic fixtures and, when
  present, the real SDK AutoDocs.
- The SDK AutoDocs are copyrighted and not part of the repository (`AutoDocs/` is
  ignored); the test fixtures only imitate their quirks.
- Choices that the code alone does not explain, such as why `SEARCH` is plain text
  and how the index is replaced, are in [docs/FORMAT.md](docs/FORMAT.md).

## License

zlib license, see [LICENSE](LICENSE). The AmigaOS 4 SDK AutoDocs that Man reads
are not part of this project and keep their own terms.

## Before the 1.1 release

- [x] Version 1.1 (4.12.2026) in the `$VER` string in `src/platform_amiga.cpp`;
      update the date if the release is later.
- [x] Status line in this README.
- [x] Name: no similar AutoDoc tool found on Aminet or OS4Depot; keep `Man`.
- [ ] Review the usage and installation instructions in this README.
- [x] Release text: OS4Depot accepts Markdown, so this README is used as is.
      Aminet is left out for now.
- [ ] Remove this checklist from the README before uploading.
- [x] A license: zlib, see [LICENSE](LICENSE).
