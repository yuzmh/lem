# Workspaces

On this page: several casks in one folder that build together.

## Make one

`lem new -w shop` makes a workspace, and `lem new` in its folder adds casks to it:

```text
shop/
  cask.lem         the workspace
  cask.lock        the commits for all casks
  front/           a cask, with its cask.lem
  lib/prices/      another one
  out/             programs and the cache of all casks
```

The `cask.lem` of the workspace has the section `[work]`:

```ini
[work]
casks = front lib/*
version = 1.2.0

[feat]
forbid = asm

[dep]
json = https://example.org/json.git v1.2.0

[profile max]
cpu = x86-64-v3
```

`casks` lists folders. A pattern such as `lib/*` takes every folder that has a `cask.lem`. The file
may also have a `[cask]`, and is then a cask of the workspace itself.

## Shared settings

What is in `[build]` (except `link`), `[feat]`, `[profile ...]` and `[target ...]` holds for every
cask. A cask may change it for itself, but cannot enable what the workspace forbids.

The version and the places of dependencies are only for those who ask with `work`:

```ini
[cask]
name = front
version = work

[dep]
prices = work
json = work
```

`prices` is another cask here, and `json` comes from the `[dep]` of the workspace, so all casks use
the same version.

## Commands

| Command                  | In the folder of the workspace                | In that of a cask |
| ------------------------ | --------------------------------------------- | ----------------- |
| `check build test bench` | all casks, one after the other                | this cask         |
| `run`                    | the cask with a program, if there is only one | this cask         |
| `update -l`              | all casks                                     | this cask         |
| `update prune clean`     | the whole workspace                           | the same          |

`-k NAME` chooses one cask from anywhere: `lem run -k front`.

Next: [Profiles](prof.md).
