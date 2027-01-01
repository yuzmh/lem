/* unix.c - What Linux, macOS and the BSDs have in common.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#include "host/unix.h"
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <glob.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* Not every BSD has a name for it, as it is the only way there.  */
#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

extern char **environ;

const char *startname;

void
hoststart (const char *name)
{
    startname = name;
}

void
endnow (int code)
{
    fflush (NULL);

#ifndef MELO_PROFILED
    /* LLVM has much to clean up that ends with the process anyway, and it may
       still be loading.  */
    _exit (code);
#endif

    exit (code);
}

void *
mapmemory (size_t size, bool islazy)
{
    void *at = mmap (NULL, size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS | (islazy ? MAP_NORESERVE : 0),
                     -1, 0);

    return at == MAP_FAILED ? NULL : at;
}

const void *
mapfile (const char *path, size_t *size, int *file)
{
    struct stat s;
    void *at = MAP_FAILED;

    *file = open (path, O_RDONLY | O_CLOEXEC);

    if (*file >= 0 && !fstat (*file, &s) && s.st_size)
        at = mmap (NULL, *size = s.st_size, PROT_READ, MAP_PRIVATE, *file, 0);

    return at == MAP_FAILED ? NULL : at;
}

bool
mapover (void *at, size_t size, int file, size_t from)
{
    return mmap (at, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED,
                 file, from)
           != MAP_FAILED;
}

bool
lookat (const char *path, struct info *info)
{
    struct stat s;

    if (stat (path, &s))
        return false;

#ifdef __APPLE__
    struct timespec t = s.st_mtimespec;
#else
    struct timespec t = s.st_mtim;
#endif

    *info = (struct info){
        .size = s.st_size,
        .file = s.st_ino,
        .volume = s.st_dev,
        .time = t.tv_sec * INT64_C (1000000000) + t.tv_nsec,
        .isfile = S_ISREG (s.st_mode),
        .isfolder = S_ISDIR (s.st_mode),
    };

    return true;
}

bool
exists (const char *path)
{
    return !access (path, F_OK);
}

bool
isrealfolder (const char *path)
{
    struct stat s;

    return !lstat (path, &s) && S_ISDIR (s.st_mode);
}

bool
newfolder (const char *path)
{
    return !mkdir (path, 0777) || errno == EEXIST;
}

bool
writeall (const char *path, const void *bytes, size_t size)
{
    char new[4096];
    struct stat s;
    int fd = -1;

    /* A pipe or a terminal stays what it is, as with /dev/stdout.  */
    bool isfile = stat (path, &s) || S_ISREG (s.st_mode);

    if (!isfile)
        fd = open (path, O_WRONLY | O_CLOEXEC);
    else if (snprintf (new, sizeof new, "%s.XXXXXX", path) < (int)sizeof new)
        fd = mkstemp (new);

    if (fd < 0)
        return false;

    size_t done = 0;

    while (done < size)
    {
        ssize_t n = write (fd, (const char *)bytes + done, size - done);

        if (n <= 0)
            break;

        done += n;
    }

    bool good = !isfile || !fchmod (fd, 0644);

    good = !close (fd) && good && done == size;

    if (isfile && (!good || rename (new, path)))
    {
        unlink (new);
        good = false;
    }

    return good;
}

bool
movefile (const char *from, const char *to)
{
    return !rename (from, to);
}

void
touch (const char *path)
{
    utimensat (AT_FDCWD, path, NULL, 0);
}

FILE *
scratch (void)
{
    FILE *f = tmpfile ();

    if (f)
        fcntl (fileno (f), F_SETFD, FD_CLOEXEC);

    return f;
}

folder_t *
openfolder (const char *path)
{
    return (folder_t *)opendir (path);
}

const char *
nextfile (folder_t *folder)
{
    struct dirent *x;

    while ((x = readdir ((DIR *)folder)))
        if (strcmp (x->d_name, ".") && strcmp (x->d_name, ".."))
            return x->d_name;

    return NULL;
}

void
closefolder (folder_t *folder)
{
    closedir ((DIR *)folder);
}

void
matchfiles (const char *pattern, void (*found) (void *data, const char *path),
            void *data)
{
    glob_t g = { 0 };

    if (!glob (pattern, 0, NULL, &g))
        for (size_t i = 0; i < g.gl_pathc; i++)
            found (data, g.gl_pathv[i]);

    globfree (&g);
}

/* What `removetree` has removed: `nftw` passes nothing along.  */
static uint64_t gonefiles, gonebytes;

/* Remove one file or an empty folder.  */
static int
removeone (const char *path, const struct stat *info, int kind, struct FTW *f)
{
    (void)f;

    if (remove (path))
        return -1;

    if (kind != FTW_DP)
    {
        gonefiles++;
        gonebytes += info->st_size;
    }

    return 0;
}

bool
removetree (const char *path, uint64_t *files, uint64_t *bytes)
{
    struct stat s;

    gonefiles = gonebytes = 0;

    if (lstat (path, &s))
        return errno == ENOENT;

    /* On macOS, `nftw` only takes folders.  */
    bool good = S_ISDIR (s.st_mode) ? !nftw (path, removeone, 32,
                                             FTW_DEPTH | FTW_PHYS | FTW_MOUNT)
                                    : !removeone (path, &s, FTW_F, NULL);

    *files += gonefiles;
    *bytes += gonebytes;

    return good;
}

bool
thisfolder (char *to, size_t size)
{
    return getcwd (to, size);
}

bool
fullpath (const char *path, char *to, size_t size)
{
    char *full = realpath (path, NULL);
    bool good = full && strlen (full) < size;

    if (good)
        strcpy (to, full);

    free (full);

    return good;
}

bool
gofolder (const char *path)
{
    return !chdir (path);
}

bool
isabsolute (const char *path)
{
    return *path == '/';
}

void
slashes (char *path)
{
    (void)path;
}

const char *
homefolder (void)
{
    return getenv ("HOME");
}

double
now (void)
{
    struct timespec t;

    clock_gettime (CLOCK_MONOTONIC, &t);

    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

int64_t
walltime (void)
{
    struct timespec t;

    clock_gettime (CLOCK_REALTIME, &t);

    return t.tv_sec * INT64_C (1000000000) + t.tv_nsec;
}

long
processid (void)
{
    return getpid ();
}

void
setvariable (const char *name, const char *value)
{
    if (value)
        setenv (name, value, 1);
    else
        unsetenv (name);
}

void *
openlibrary (const char *path)
{
    return dlopen (path, RTLD_NOW | RTLD_LOCAL);
}

void *
openshared (const char *name, const char *version)
{
    void *library = NULL;

    for (const char *const *form = libraryforms[version != NULL];
         !library && *form; form++)
    {
        char path[4096];

        snprintf (path, sizeof path, *form, name, version);
        library = openlibrary (path);
    }

    return library;
}

void *
symbolof (void *library, const char *name)
{
    return dlsym (library, name);
}

const char *
libraryerror (void)
{
    return dlerror ();
}

bool
onthreads (unsigned n, size_t stack, void *(*run) (void *))
{
    pthread_t threads[n];
    pthread_attr_t how;
    unsigned started = 0;

    pthread_attr_init (&how);
    pthread_attr_setstacksize (&how, stack);

    while (started < n && !pthread_create (threads + started, &how, run, NULL))
        started++;

    for (unsigned i = 0; i < started; i++)
        pthread_join (threads[i], NULL);

    pthread_attr_destroy (&how);

    return started == n;
}

void
inback (void *(*run) (void *))
{
    pthread_t thread;

    if (!pthread_create (&thread, NULL, run, NULL))
        pthread_detach (thread);
}

static pthread_mutex_t locks[numlocks]
    = { PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER,
        PTHREAD_MUTEX_INITIALIZER };

void
takelock (enum mutex which)
{
    pthread_mutex_lock (locks + which);
}

void
droplock (enum mutex which)
{
    pthread_mutex_unlock (locks + which);
}

const char *
startchild (struct child *child, char *const *args, FILE *out)
{
    posix_spawn_file_actions_t to;
    pid_t pid;

    posix_spawn_file_actions_init (&to);

    if (out)
    {
        posix_spawn_file_actions_adddup2 (&to, fileno (out), 1);
        posix_spawn_file_actions_adddup2 (&to, fileno (out), 2);
    }

    int bad = posix_spawnp (&pid, args[0], &to, NULL, args, environ);

    posix_spawn_file_actions_destroy (&to);

    if (bad)
        return strerror (bad);

    child->id = pid;

    return NULL;
}

uint32_t
waitfor (const struct child *all, uint32_t n, struct outcome *end)
{
    for (;;)
    {
        int status;
        pid_t pid = waitpid (n == 1 ? (pid_t)all->id : -1, &status, 0);

        for (uint32_t i = 0; i < n; i++)
            if (all[i].id == pid)
            {
                end->status = WIFEXITED (status) ? WEXITSTATUS (status) : -1;
                end->isabort
                    = WIFSIGNALED (status) && WTERMSIG (status) == SIGABRT;

                return i;
            }
    }
}

const char *
runinstead (char *const *args)
{
    execvp (args[0], args);

    return strerror (errno);
}
