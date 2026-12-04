# Testing on AmigaOS 4

Manual tests to run on AmigaOS 4 before a release. The host tests
(`make -f makefile.host test`) cover the parser, index and lookup; these cover
the AmigaOS-specific parts and the command as a whole. Run them in AmigaShell;
`Echo $RC` shows the return code of the previous command. Inside quotes,
AmigaShell treats `*` as an escape character: write `**` for a literal `*`.
Quote only the value (`SEARCH="a b"`): a quoted `"SEARCH=a b"` is not
recognized as a keyword and becomes the NAME argument.

Running with another `DOCPATH` changes the index, so finish with `Man REBUILD`.

## 1. Build and install

```text
make -f makefile.amigaos4 clean
make -f makefile.amigaos4
Version Man FULL
```

Expected: the build succeeds and `Version` shows `Man 1.1 (<date>)`; without
`FULL` it shows only the version number.

Install script, in a directory with `Man` and `Install-Man` (as in the release
archive). Keep a copy of `S:User-Startup` first.

- **First install:** remove the `;BEGIN Man` ... `;END Man` block from
  `S:User-Startup`, then `Execute Install-Man`. Expected: "Added Man to
  S:User-Startup.", the block at the end of the file, `Man: N entries in M files`,
  and `Man AllocVec` works in the same shell.
- **Run again:** `Execute Install-Man`. Expected: "S:User-Startup already assigns
  Man:", no second block, and Man is copied again.
- **Wrong directory:** `Execute Install-Man` where there is no `Man`. Expected:
  "Run this script in the directory that contains Man.", RC 10.
- **After a reboot:** `Man AllocVec` works in a new shell.

## 2. Basic lookup

| Command | Expected |
|---|---|
| `Man REBUILD` | `Man: 2865 entries in 171 files` (SDK AutoDocs) |
| `Man AllocVecTags SECTION=SYNOPSIS,RESULT` | the two sections only |
| `Man AllocVec()` | the AllocVec entry; the `()` is accepted |
| `Man exec.library/debug/StackTrace` | an interface entry |
| `Man "IExec->AllocVec"` | the AllocVec entry |
| `Man OpenDevice` | list of 8 entries, RC 5 |
| `Man OpenDevice LIB=exec` | the exec.library entry |
| `Man socket` | one entry, not ambiguous |
| `Man dos` | the dos.library entry list |
| `Man FILES` | 171 files with entry counts |

## 3. SEARCH

| Command | Expected |
|---|---|
| `Man SEARCH=#include LIB=dos` | e.g. `dos.library/CreateNewProc: #include <proto/dos.h>`; no lines with just "include" |
| `Man SEARCH="struct Task **" LIB=exec` | lines containing `struct Task *` (`**` is `*` in quotes) |
| `Man SEARCH="#?(MEMF_ANY\|MEMF_CLEAR)" LIB=exec LIST` | `Allocate`, `AllocMem`, `AllocVecTags` ...; no "bad pattern" |
| `Man Alloc#? SEARCH=#?CLEAR LIST` | patterns in both NAME and SEARCH |
| `Man SEARCH=zzzz` | `no entries contain 'zzzz'`, RC 5 |
| `Man SEARCH=MEMF_SHARED` | finishes in about a second |

## 4. SEE ALSO

| Command | Expected |
|---|---|
| `Man AddDevice` | references underlined; `See also: exec.library/OpenDevice exec.library/CloseDevice` |
| `Man dos/Open` | underlined references, no See also line |
| `Man p96AllocBitMap` | `See also: graphics.library/AllocBitMap` |
| `Man AddDevice NOCOLOR` | no bold or underline |

## 5. Index and error handling

- **Missing volume:** `Man AllocVec DOCPATH="EIOLE:;SDK:Documentation/AutoDocs"`.
  Expected: an error about `EIOLE:` without a requester, then the entry. Then
  `Dir EIOLE:` must show the "insert volume" requester again (cancel it); this
  checks that Man restored the requester setting.
- **Empty DOCPATH:** `Man AllocVec DOCPATH=";"`. Expected:
  `no AutoDoc directories in DOCPATH`, RC 20.
- **Duplicate directories:**
  `Man FILES DOCPATH="SDK:Documentation/AutoDocs;sdk:documentation/autodocs/"`.
  Expected: 171 files, no duplicates. `Man socket` with the same `DOCPATH` shows
  one entry.
- **Broken index:** `Echo garbage >Man:Man.index`, then `Man AllocVec`.
  Expected: `Man: indexing 171 files...` and the entry.
- **Ctrl-C while indexing:** `Delete Man:Man.index`, then `Man AllocVec` and
  press Ctrl-C at once. Expected: `***Break`, RC 5, and no `Man:Man.index`.
  Indexing may be too fast to interrupt.
- **Reader and writer at the same time:**
  1. In one shell: `Type Man:Man.index | More`, and leave More open, so the index
     stays open.
  2. In another shell: `Man REBUILD`. Expected: no "cannot save index".
  3. Close More. `List Man:` shows the new `Man.index`, and possibly
     `Man.index.old`, which is deleted on the next save.
- **Soft link:**
  ```text
  MakeDir RAM:linkdocs
  MakeLink RAM:linkdocs/exec2.doc SDK:Documentation/AutoDocs/exec.doc SOFT
  Man FILES DOCPATH=RAM:linkdocs
  Man AllocVec DOCPATH=RAM:linkdocs SECTION=NAME
  ```
  Expected: `exec2.doc` with 235 entries, and the NAME section of AllocVec. Use
  a disk partition instead of RAM: if RAM: does not support soft links.
- **Without the Man: assign:** `Assign Man: REMOVE`, run `Man AllocVec` from the
  installation directory, and check that `Man.index` is created there
  (`PROGDIR:`). Restore the assign afterwards.

## 6. Help and cleanup

- `Man ?`, then `?` at the template prompt. Expected: the extended help, with
  `#?` patterns mentioned under SEARCH.
- `Man` without arguments. Expected: "required argument missing", the help, RC 20.
- Finally `Man REBUILD` to restore the normal index.
