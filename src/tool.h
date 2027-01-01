/* tool.h - What the files of this folder share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_TOOL_H
#define MELO_TOOL_H

#include "melo.h"

/* A cask that this one needs.  */
struct depend
{
    sym_t name;
    sym_t from;       /* A folder, `work`, or the address of a repository.  */
    const char *want; /* A tag, a branch or a commit, for a repository. */
    uint32_t pos;
};

/* What a profile changes.  */
struct profile
{
    uint8_t lto;
    bool isdebug;
    struct machine machine;
};

/* What a cask needs to be built for one target.  */
struct goal
{
    const char *name;
    const char *root, *run; /* Each can be NULL.  */
    struct machine machine;
};

typedef struct cask cask_t;

/* What a file cask.melo says.  */
struct cask
{
    const char *folder;
    sym_t name; /* A workspace can have none, which is 0.  */
    const char *version;
    int level; /* Of `run` and `test`, or -1.  */
    nums_t libraries;
    feats_t feats;
    nums_t late; /* The files that others only read when they name them.  */
    vec (struct depend) depends;
    const char *target; /* The one to build for, or NULL.  */
    vec (struct goal) goals;
    struct profile profiles[l_max + 1];

    /* The workspace that this belongs to, which can be itself, or NULL.  */
    const cask_t *work;
    vec (const char *) members; /* The folders of its casks.  */
};

/* What `melo` can do.  */
enum action
{
    c_new,
    c_build,
    c_run,
    c_check,
    c_test,
    c_bench,
    c_add,
    c_prune,
    c_clean,
    c_update
};

/* What the command line says.  Some of it goes to `options` at once.  */
struct args
{
    uint8_t command;
    const char *file; /* The file or the folder, or NULL.  */
    const char *path, *filter, *target;
    const char *only;           /* The cask that -k names.  */
    const char *name, *version; /* What -n and -t say of a dependency.  */
    char **rest;                /* The arguments for the program, or NULL.  */
    char **line;                /* The whole command line.  */
    int level, lto, output;     /* Each is -1 if nothing is said.  */
    struct machine machine;
    bool islibrary, iswork; /* What `new` makes.  */
    bool islist, ismir;
    bool issettings; /* Only show the settings of the machine.  */
};

extern struct args args;

/* Read the command line.  After a mistake or `-h`, this does not return.  */
void readargs (int argc, char **argv);

/* The folder for all that can be made again: programs, in a folder for each
   profile, and the cache.  */
#define outside "out"
#define cachepath outside "/.cache"

/* The names of `enum lto`, and a NULL.  */
extern const char *const ltos[];

/* Return the number of TEXT in the N texts at NAMES, which a NULL can end
   before that, or -1.  */
int oneof (const char *text, const char *const *names, int n);

/* Set what KEY of X means to VALUE, and return whether there is such a key.  At
   POS is what asks for it, or 0 for the command line.  */
bool setmachine (struct machine *x, const char *key, const char *value,
                 uint32_t pos);

/* Return the file cask.melo in FOLDER, with what its workspace says.  */
const cask_t *readcask (const char *folder);

/* Forget all casks, and return P as it is after reading it again.  */
const cask_t *readagain (const cask_t *p);

/* Read that file for the first time.  W is its workspace, or NULL.  */
const cask_t *parsecask (const char *folder, const cask_t *w);

/* Return PATH as seen from FOLDER, without steps back where there are none.  */
const char *joined (const char *folder, const char *path);

/* Return PATH without the slashes at its end: `app/` is the same as `app`.  */
const char *unslashed (const char *path);

/* Return whether TEXT can be the name of a cask.  */
bool isname (const char *text);

/* Go to the folder of the workspace, or of the cask, that the current folder
   belongs to.  Return the cask of the current folder, or NULL if there is
   none.  */
const cask_t *findwork (void);

/* Return PATH, which somebody named before `findwork`.  */
const char *fromuser (const char *path);

/* Go back to where `findwork` was called.  */
void goback (void);

/* Return the cask NAME of the workspace W, or NULL.  */
const cask_t *caskof (const cask_t *w, sym_t name);

/* Make sure that the workspace W has the new cask at the full path FOLDER.  */
void joinwork (const cask_t *w, const char *folder);

/* Add all casks that P needs, and those that these need.  With ISNEW, the
   newest commits are taken, and not those of cask.lock.  */
void adddepends (const cask_t *p, bool isnew);

/* Return the folder with the repository of D, which is read from the net if it
   is not there.  */
const char *fetch (const struct depend *d, bool isnew);

/* Copy the repository of D to the new folder TO, in the state of WANT, and
   return the commit.  */
const char *download (const struct depend *d, const char *want, const char *to);

/* Add the cask `core` that P asks for, or the usual one if P is NULL or says
   nothing.  With ISNEW, a new commit is taken.  */
void addcore (const cask_t *p, bool isnew);

/* Add `std` for the cask P, if the target has a library for C.  */
void addstandard (const cask_t *p, bool isnew);

/* Return the folder of the standard casks.  */
const char *stdfolder (void);

/* Add `core` and `std` for P, from a file if there is one for the options KEY,
   and else make it.  Return P, which is read again then, as names have other
   numbers.  This also opens cask.lock.  */
const cask_t *addstandards (const cask_t *p, melokey_t key);

/* Read the file with the standard casks for the options KEY.  Return
   false if there is none, or if something in them changed.  */
bool readlib (melokey_t key);

/* Write it, and take all probes from number BEFORE on for its own.  */
void writelib (melokey_t key, uint32_t before);

/* Return the hash of that file, or 0 if there is none or something changed.  */
uint64_t libsum (melokey_t key);

/* Return STAMP with what the standard casks are for P.  A program with this key
   is as it was if its own files are.  */
melokey_t withlib (const cask_t *p, melokey_t stamp, melokey_t key);

/* Return the folder of D, which the cask in FOLDER needs.  */
const char *folderof (const struct depend *d, const char *folder, bool isnew);

/* Find the newest commits of all that P and the casks of its workspace need. */
void updateall (const cask_t *p);

/* Write the dependency that the command line names to the file of P.  */
void adddep (const cask_t *p);

/* Read and write cask.lock.  With ISALL, what nobody asked for goes away.  */
void openlock (void);
void closelock (bool isall);

/* Remove the casks from Git that cask.lock does not name.  */
void prunecasks (void);

/* Print the casks that P needs, each behind the one that needs it.  */
void printtree (const cask_t *p, int depth);

/* Make a cask called NAME in FOLDER, which belongs to a workspace with
   ISMEMBER.  */
void newcask (const char *folder, const char *name, bool islibrary,
              bool ismember);

/* Make a workspace in FOLDER.  */
void newwork (const char *folder);

/* Return whether the build at PATH is there, and nothing that it was made of
   has changed.  SAVESTATE remembers the files of this build.  */
bool isfresh (const char *path, melokey_t key);
void savestate (const char *path, melokey_t key);

/* Add to TO what the probes from number FROM on are like, or return false if
   one has changed since it was read.  ARESAME tells whether the SIZE bytes of
   this at AT still hold.  What is in the folder HOME may be somewhere else
   then; HOME can be NULL.  */
bool addseen (chars_t *to, uint32_t from, const char *home);
bool aresame (const char *at, size_t size, const char *home);

/* Put the words of `options.runner` into ARGS, and return how many there are.
 */
#define mostwords 32
int addrunner (char **args);

/* Run all TESTS or benches in the program at PATH, and return whether one of
   them failed.  */
bool runtests (const char *path, const nums_t *tests);
bool runbenches (const char *path, const nums_t *benches);

/* Read the files in the folder KIND of the cask P, which is `test` or `bench`.
   They know the cask as ROOT.  */
void loadmore (const cask_t *p, const char *kind, decl_t root);

/* Check and make all functions of the standard casks that have no <>, so that
   they can go to a file.  */
void checklib (void);

/* Check all declarations that are there, and return the functions that the
   program begins with.  */
nums_t checkall (decl_t root, const char *filter);

#endif /* MELO_TOOL_H */
