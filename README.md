# Console Notepad

[![Build](https://github.com/ceylintacr/console-notepad/actions/workflows/build.yml/badge.svg)](https://github.com/ceylintacr/console-notepad/actions/workflows/build.yml)
![C11](https://img.shields.io/badge/C-C11-6E5A7E)
![Windows](https://img.shields.io/badge/Windows-10%20%7C%2011-6E5A7E)

**English** · [Türkçe](README.tr.md)

A text editor that runs in the Windows console, written in C with no library other than the Windows API. The interface is in Turkish.

<p align="center"><img src="docs/demo.gif" alt="Opening a file, typing, searching, replacing a word everywhere and undoing it" width="720"></p>
<p align="center"><sub>Opening a file, searching as you type, replacing a word everywhere, then undoing it in one step.</sub></p>

## What it does

- Opens files from a built-in file browser or from the command line.
- Undo and redo work word by word. Pasting, deleting a selection and replacing all count as one step.
- Search finds matches as you type and ignores case.
- Selection, word jumps and the Windows clipboard work as in other editors.
- Asks before unsaved text is lost.

| Key | Action |
|---|---|
| `Ctrl+S`, `Ctrl+Shift+S` | Save, save as |
| `Ctrl+O`, `Ctrl+N` | Open, new file |
| `Ctrl+Z`, `Ctrl+Y` | Undo, redo |
| `Ctrl+F`, `F3`, `Shift+F3` | Find, next, previous |
| `Ctrl+H` | Replace all |
| `Shift` + arrows, `Ctrl+A` | Select, select all |
| `F1` | All shortcuts |
| `Ctrl+Q` | Quit |

## Build

You need `gcc` from MinGW-w64.

```bat
.\build.bat
.\notdefteri.exe notes.txt
```

`.\build.bat test` runs the tests.

## How it is put together

```
├── src/
│   ├── main.c          shortcuts, questions, open and save
│   ├── editor.c        the text, selection, search, undo
│   ├── buffer.c        text in memory
│   ├── cursor.c        lines, words and columns
│   ├── undo.c          history of changes
│   ├── utf8.c          letters that take more than one byte
│   ├── file.c          reading and writing files
│   ├── screen.c        drawing
│   ├── file_browser.c  choosing a file or folder
│   └── console.c       keys, output and clipboard
├── tests/
└── build.bat
```

- **Every change goes through one function.** It records what was removed and what was added, so undo cannot miss an operation. A test makes random edits, undoes all of them and checks that the first text is back.
- **Turkish letters take two bytes in UTF-8.** The cursor moves by letter, not by byte.
- **Search treats I, ı, İ and i as the same letter,** so `istanbul` finds `İSTANBUL`. Replace is stricter and changes exact matches only.
- **Saving writes a temporary file first,** then puts it in place of the old one. If writing fails, the old file is untouched.
- **Files keep their line endings.** Old Turkish files (Windows-1254) are converted to UTF-8.

## Limits

- Windows only, and files up to 64 MB.
- Long lines scroll sideways. They do not wrap.
- Closing the console window with the mouse does not ask about unsaved text.
- Emoji made of several parts, such as families, may be drawn wider than they are.
