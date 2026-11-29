# Man

Shows AutoDoc entries in the AmigaOS 4 shell, like `man` on Unix.

Status: phase 1. Only `exec.doc` is read; an index of all AutoDocs comes in
phase 2. See [DESIGN.md](DESIGN.md) (in Finnish) for the plan and the AutoDoc
format notes.

## Usage

```
Man NAME,SECTION/K,LIST/S,NOCOLOR/S,DOCPATH/K
```

```
Man AllocVecTags
Man AllocVecTags SECTION=SYNOPSIS,RESULT
Man exec.library/debug/StackTrace
Man "IExec->AllocVec"          ; quotes needed, '>' redirects in the shell
Man #?Semaphore#?              ; AmigaDOS pattern, lists matches
Man exec LIST                  ; all exec.library entries
```

- `Man ?` shows the template; typing `?` again at the prompt shows help.
- Names are case-insensitive. A library or interface prefix narrows the search.
- `SECTION` takes a comma-separated list; plural and spaces are ignored
  (`result` matches `RESULTS`, `seealso` matches `SEE ALSO`).
- `DOCPATH` is a semicolon-separated list of AutoDoc directories, default
  `SDK:Documentation/AutoDocs`.
- Return codes: 0 found, 5 not found or ambiguous, 10 file error, 20 bad arguments.

## Installation

```
;BEGIN Man
Assign Man: SYS:Utilities/Man
Path Man: ADD
;END Man
```

## Building

On AmigaOS 4 (newlib):

```
make -f makefile.amigaos4
```

On macOS, for development; `test` also checks against the real AutoDocs if
they are copied to `AutoDocs/` (not part of the repository):

```
make -f makefile.macos
make -f makefile.macos test
```

Unix shells treat `#`, `?` and `*` specially, so quote patterns there:
`./man-macos '#?Semaphore#?'`.
