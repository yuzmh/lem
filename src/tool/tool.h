/* tool.h - What the files of this folder share.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef LEM_TOOL_H
#define LEM_TOOL_H

#include "lem.h"

/* A cask that this one needs.  */
struct depend
{
    const char *name, *from; /* A folder, or the address of a repository.  */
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

/* What a file cask.lem says.  */
struct cask
{
    const char *folder;
    const char *name, *version;
    int level; /* Of `run` and `test`, or -1.  */
    nums_t libraries;
    feats_t feats;
    vec (struct depend) depends;
    const char *target; /* The one to build for, or NULL.  */
    vec (struct goal) goals;
    struct profile profiles[l_max + 1];
};

typedef struct cask cask_t;

/* The folder for all that can be made again, and the one for programs.  */
#define hidden ".lem"
#define outside "out"

/* The names of the profiles, in the order of `enum level`.  */
extern const char *const levels[l_max + 1];

/* Return the number of TEXT in the N texts at NAMES, or -1.  */
int oneof (const char *text, const char *const *names, int n);

/* Set what KEY of X means to VALUE, and return whether there is such a key.  At
   POS is what asks for it, or 0 for the command line.  */
bool setmachine (struct machine *x, const char *key, const char *value,
                 uint32_t pos);

/* Return the file cask.lem in FOLDER.  */
cask_t readcask (const char *folder);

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

/* Return the folder of D, which the cask in FOLDER needs.  */
const char *folderof (const struct depend *d, const char *folder, bool isnew);

/* Read and write cask.lock.  */
void openlock (void);
void closelock (void);

/* Print the casks that P needs, each behind the one that needs it.  */
void printtree (const cask_t *p, int depth);

/* Make a cask called NAME in FOLDER.  */
void newcask (const char *folder, const char *name, bool islibrary);

/* Return whether the build at PATH is there, and nothing that it was made of
   has changed.  SAVESTATE remembers the files of this build.  */
bool isfresh (const char *path);
void savestate (const char *path);

/* Put the words of `options.runner` into ARGS, and return how many there are.
 */
#define mostwords 32
int addrunner (char **args);

/* Run all TESTS or benches in the program at PATH, and return whether one of
   them failed.  */
bool runtests (const char *path, const nums_t *tests);
bool runbenches (const char *path, const nums_t *benches);

/* Read the files in FOLDER, which is `test` or `bench`.  They know the cask
   ROOT as NAME.  */
void loadmore (const char *folder, const char *name, decl_t root,
               feats_t feats);

/* Check all declarations that are there, and return the functions that the
   program begins with.  */
nums_t checkall (decl_t root, const char *filter);

#endif /* LEM_TOOL_H */
