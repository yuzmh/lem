# Editors

On this page: what an editor can know of a Melo program.

`melsp` is a language server: a program that an editor starts and asks. It is the compiler
itself, so it shows the same mistakes as `melo check`, while you type and before the file is saved.

| In the editor    | What it shows                                                   |
| ---------------- | --------------------------------------------------------------- |
| Mistakes         | all errors and warnings of the cask, with their notes           |
| Completion       | the members behind `.` and `::`, and else the names one can see |
| Hover            | the type of a variable, or the head of an item and its comment  |
| Go to definition | where a variable, a field or an item is declared                |
| Find references  | all places that name it                                         |
| Format           | the file as `melo fmt` writes it                                |
| Rename           | edits for the declaration and resolved uses in the checked cask |
| Signature help   | the head and current argument of a resolved call                |
| Document symbols | named declarations in this file                                 |
| Semantic tokens  | variables, functions and types                                  |
| Quick fixes      | imports for unknown names from other modules of this cask       |

After an edit the server checks the cask. Completion of a bare name reuses that check when the
module is known. Member and path completion still check a copy with a name at the cursor.
For a parameter such as `a: &T` with `T: Show`, `a.` can offer methods of `Show`.
Import suggestions cover public items of the same cask. Review renames before applying them,
especially across casks or where names can hide one another.

## Build it

```sh
melo build -k lsp
```

This makes `out/max/melsp`. It has to stay beside `melo`, as both use the same casks.

## Tell the editor

It speaks LSP over its input and output, and needs no flags. In Helix, this goes to
`languages.toml`:

```toml
[language-server.melo]
command = "melsp"

[[language]]
name = "melo"
scope = "source.melo"
file-types = ["me"]
comment-token = "//"
indent = { tab-width = 4, unit = "    " }
language-servers = ["melo"]
```

In Neovim 0.11 and later:

```lua
vim.filetype.add({ extension = { me = "melo" } })
vim.lsp.config("melo", { cmd = { "melsp" }, filetypes = { "melo" } })
vim.lsp.enable("melo")
```

It checks the whole cask after each change. For the compiler of Melo, with 7,000 functions, that
takes a sixth of a second.

Next: [Programs as C](c.md).
