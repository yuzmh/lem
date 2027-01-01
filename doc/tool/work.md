# Workspaces

On this page: several casks in one folder that build together.

## Make one

`melo new -w shop` makes a workspace, and `melo new` in its folder adds casks to it:

```text
shop/
  cask.melo         the workspace
  cask.lock        the commits for all casks
  front/           a cask, with its cask.melo
  lib/prices/      another one
  out/             programs and the cache of all casks
```

The `cask.melo` of the workspace lists them with `casks`:

```ini
casks = front lib/*
version = 1.2.0
forbid = asm

[dep]
json = https://example.org/json.git v1.2.0

[max]
cpu = x86-64-v3
```

`casks` lists folders. A pattern such as `lib/*` takes every folder that has a `cask.melo`. The file
may also have a `name`, and is then a cask of the workspace itself.

## Shared settings

`profile`, `target`, `forbid` and the sections of profiles and targets hold for every
cask. A cask may change them for itself, but cannot allow what the workspace forbids.

The version and the places of dependencies are only for those who ask with `work`:

```ini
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

`-k NAME` chooses one cask from anywhere: `melo run -k front`.

`melo build` leaves out a library that another cask here needs, as the programs have what they use of
it. Name it with `-k` to build it.

A cask in a folder `out` belongs to no workspace around that, as all there was made by a build.

Next: [Profiles](prof.md).
