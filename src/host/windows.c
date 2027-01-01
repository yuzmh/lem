/* windows.c - Windows, with MinGW.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT

   `melo.rc` tells Windows that all texts of this program are UTF-8, so the
   functions for bytes take any name.  */

#include "host/host.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

/* These need what `windows.h` declares.  */
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <psapi.h>
#include <stdlib.h>
#include <string.h>

/* Memory.  Linux takes a page when it is first used.  Here lazy memory is only
   reserved, with no access as its mark, and a fault commits what it needs.  */

static LONG CALLBACK
commit (EXCEPTION_POINTERS *x)
{
    const EXCEPTION_RECORD *r = x->ExceptionRecord;
    MEMORY_BASIC_INFORMATION m;

    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION
        || !VirtualQuery ((void *)r->ExceptionInformation[1], &m, sizeof m)
        || m.State != MEM_RESERVE || m.Type != MEM_PRIVATE
        || m.AllocationProtect != PAGE_NOACCESS)
        return EXCEPTION_CONTINUE_SEARCH;

    /* Some pages around it, too, as a fault takes long.  */
    size_t size = m.RegionSize < 0x10000 ? m.RegionSize : 0x10000;

    return VirtualAlloc (m.BaseAddress, size, MEM_COMMIT, PAGE_READWRITE)
               ? EXCEPTION_CONTINUE_EXECUTION
               : EXCEPTION_CONTINUE_SEARCH;
}

void
hoststart (const char *name)
{
    (void)name;
    AddVectoredExceptionHandler (1, commit);
    SetConsoleOutputCP (CP_UTF8);

    /* Lines end as on all other systems.  */
    _set_fmode (_O_BINARY);

    for (int i = 0; i < 3; i++)
        _setmode (i, _O_BINARY);
}

void
endnow (int code)
{
    fflush (NULL);
    TerminateProcess (GetCurrentProcess (), code);
    abort ();
}

void *
mapmemory (size_t size, bool islazy)
{
    DWORD how = islazy ? MEM_RESERVE : MEM_RESERVE | MEM_COMMIT;
    DWORD access = islazy ? PAGE_NOACCESS : PAGE_READWRITE;

    return VirtualAlloc (NULL, size, how, access);
}

const void *
mapfile (const char *path, size_t *size, int *file)
{
    /* Nobody can replace a file that is mapped here, so this reads it.  */
    HANDLE h
        = CreateFileA (path, GENERIC_READ,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                       NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    LARGE_INTEGER n;
    DWORD got = 0;
    void *at = NULL;

    *file = -1;

    if (h == INVALID_HANDLE_VALUE)
        return NULL;

    if (GetFileSizeEx (h, &n) && n.QuadPart && n.QuadPart <= MAXDWORD)
        at = mapmemory (n.QuadPart, false);

    if (at && ReadFile (h, at, n.QuadPart, &got, NULL))
        *size = got;

    CloseHandle (h);

    return got ? at : NULL;
}

bool
mapover (void *at, size_t size, int file, size_t from)
{
    (void)at, (void)size, (void)file, (void)from;

    return false;
}

void
advise (void *at, size_t size, bool isused)
{
    (void)at, (void)size, (void)isused;
}

/* Files and folders.  */

/* Return the time T in nanoseconds since 1970.  */
static int64_t
nanos (FILETIME t)
{
    uint64_t ticks = (uint64_t)t.dwHighDateTime << 32 | t.dwLowDateTime;

    return ((int64_t)ticks - INT64_C (116444736000000000)) * 100;
}

/* Open PATH, which can be a folder, only to ask or set what it is like.  */
static HANDLE
openentry (const char *path, DWORD access)
{
    return CreateFileA (path, access,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
}

bool
lookat (const char *path, struct info *info)
{
    HANDLE h = openentry (path, 0);
    BY_HANDLE_FILE_INFORMATION x;

    if (h == INVALID_HANDLE_VALUE)
        return false;

    bool good = GetFileInformationByHandle (h, &x);

    CloseHandle (h);

    if (!good)
        return false;

    bool isfolder = x.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY;

    *info = (struct info){
        .size = (uint64_t)x.nFileSizeHigh << 32 | x.nFileSizeLow,
        .file = (uint64_t)x.nFileIndexHigh << 32 | x.nFileIndexLow,
        .volume = x.dwVolumeSerialNumber,
        .time = nanos (x.ftLastWriteTime),
        .isfile = !isfolder,
        .isfolder = isfolder,
    };

    return true;
}

bool
exists (const char *path)
{
    return GetFileAttributesA (path) != INVALID_FILE_ATTRIBUTES;
}

bool
isrealfolder (const char *path)
{
    DWORD a = GetFileAttributesA (path);

    return a != INVALID_FILE_ATTRIBUTES
           && (a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
                  == FILE_ATTRIBUTE_DIRECTORY;
}

bool
newfolder (const char *path)
{
    if (CreateDirectoryA (path, NULL)
        || GetLastError () == ERROR_ALREADY_EXISTS)
        return true;

    /* The root of a drive is there, but cannot be made.  */
    return exists (path);
}

bool
movefile (const char *from, const char *to)
{
    return MoveFileExA (from, to, MOVEFILE_REPLACE_EXISTING);
}

bool
writeall (const char *path, const void *bytes, size_t size)
{
    static LONG count;
    char new[4096];

    if (snprintf (new, sizeof new, "%s.%lu.%ld", path, GetCurrentProcessId (),
                  InterlockedIncrement (&count))
        >= (int)sizeof new)
        return false;

    FILE *f = fopen (new, "wb");

    if (!f)
        return false;

    bool good = fwrite (bytes, 1, size, f) == size;

    good = !fclose (f) && good && movefile (new, path);

    if (!good)
        remove (new);

    return good;
}

void
touch (const char *path)
{
    HANDLE h = openentry (path, FILE_WRITE_ATTRIBUTES);
    FILETIME t;

    if (h == INVALID_HANDLE_VALUE)
        return;

    GetSystemTimeAsFileTime (&t);
    SetFileTime (h, NULL, NULL, &t);
    CloseHandle (h);
}

FILE *
scratch (void)
{
    char folder[MAX_PATH], path[MAX_PATH];

    /* `D` removes it when it is closed, and `N` keeps it from children.  */
    if (!GetTempPathA (sizeof folder, folder)
        || !GetTempFileNameA (folder, "melo", 0, path))
        return NULL;

    return fopen (path, "w+bDN");
}

struct folder
{
    HANDLE find;
    bool isfirst;
    WIN32_FIND_DATAA data;
};

folder_t *
openfolder (const char *path)
{
    char all[4096];
    folder_t *d = malloc (sizeof *d);

    if (!d || snprintf (all, sizeof all, "%s/*", path) >= (int)sizeof all)
        return free (d), NULL;

    d->find = FindFirstFileA (all, &d->data);
    d->isfirst = true;

    if (d->find == INVALID_HANDLE_VALUE)
        return free (d), NULL;

    return d;
}

const char *
nextfile (folder_t *d)
{
    while (d->isfirst || FindNextFileA (d->find, &d->data))
    {
        const char *name = d->data.cFileName;

        d->isfirst = false;

        if (strcmp (name, ".") && strcmp (name, ".."))
            return name;
    }

    return NULL;
}

void
closefolder (folder_t *d)
{
    FindClose (d->find);
    free (d);
}

/* Return whether NAME fits the N bytes of PATTERN.  */
static bool
fits (const char *pattern, size_t n, const char *name)
{
    if (!n)
        return !*name;

    if (*pattern == '*')
        return fits (pattern + 1, n - 1, name)
               || (*name && fits (pattern, n, name + 1));

    if (!*name)
        return false;

    const char *end = *pattern == '[' ? memchr (pattern + 1, ']', n - 1) : NULL;

    if (end)
    {
        bool isnot = pattern[1] == '!', isin = false;

        for (const char *at = pattern + 1 + isnot; at < end; at++)
            if (at + 2 < end && at[1] == '-')
                isin |= *name >= at[0] && *name <= at[2], at += 2;
            else
                isin |= *name == *at;

        return isin != isnot
               && fits (end + 1, n - (end + 1 - pattern), name + 1);
    }

    return (*pattern == '?' || *pattern == *name)
           && fits (pattern + 1, n - 1, name + 1);
}

/* Compare two names.  */
static int
compare (const void *a, const void *b)
{
    return strcmp (*(char *const *)a, *(char *const *)b);
}

/* Match PATTERN from AT on, where the folders before it are known.  */
static void
matchfrom (const char *pattern, size_t at,
           void (*found) (void *data, const char *path), void *data)
{
    /* The next part with a sign in it.  */
    for (;;)
    {
        size_t n = strcspn (pattern + at, "/");

        if (strcspn (pattern + at, "*?[") < n)
            break;

        if (!pattern[at + n])
        {
            if (exists (pattern))
                found (data, pattern);

            return;
        }

        at += n + 1;
    }

    size_t n = strcspn (pattern + at, "/");
    char folder[4096];

    snprintf (folder, sizeof folder, "%.*s", at ? (int)at - 1 : 1,
              at ? pattern : ".");

    folder_t *d = openfolder (folder);
    char **names = NULL;
    size_t count = 0;

    for (const char *name; d && (name = nextfile (d));)
        if ((*name != '.' || pattern[at] == '.')
            && fits (pattern + at, n, name))
        {
            names = realloc (names, (count + 1) * sizeof *names);
            names[count++] = strdup (name);
        }

    if (d)
        closefolder (d);

    if (count)
        qsort (names, count, sizeof *names, compare);

    for (size_t i = 0; i < count; i++)
    {
        char path[4096];
        size_t before = at + strlen (names[i]);

        snprintf (path, sizeof path, "%.*s%s%s", (int)at, pattern, names[i],
                  pattern + at + n);

        if (pattern[at + n])
            matchfrom (path, before + 1, found, data);
        else
            found (data, path);

        free (names[i]);
    }

    free (names);
}

void
matchfiles (const char *pattern, void (*found) (void *data, const char *path),
            void *data)
{
    matchfrom (pattern, 0, found, data);
}

bool
removetree (const char *path, uint64_t *files, uint64_t *bytes)
{
    DWORD a = GetFileAttributesA (path);

    if (a == INVALID_FILE_ATTRIBUTES)
        return GetLastError () == ERROR_FILE_NOT_FOUND
               || GetLastError () == ERROR_PATH_NOT_FOUND;

    /* Git keeps its objects read-only, which stops a removal.  */
    if (a & FILE_ATTRIBUTE_READONLY)
        SetFileAttributesA (path, a & ~FILE_ATTRIBUTE_READONLY);

    if (!(a & FILE_ATTRIBUTE_DIRECTORY))
    {
        struct info info = { 0 };

        lookat (path, &info);

        if (!DeleteFileA (path))
            return false;

        ++*files;
        *bytes += info.size;

        return true;
    }

    bool good = true;

    /* A link goes, and not what it leads to.  */
    folder_t *d = a & FILE_ATTRIBUTE_REPARSE_POINT ? NULL : openfolder (path);

    for (const char *name; good && d && (name = nextfile (d));)
    {
        char inner[4096];

        good = snprintf (inner, sizeof inner, "%s/%s", path, name)
                   < (int)sizeof inner
               && removetree (inner, files, bytes);
    }

    if (d)
        closefolder (d);

    return good && RemoveDirectoryA (path);
}

bool
thisfolder (char *to, size_t size)
{
    DWORD n = GetCurrentDirectoryA (size, to);

    if (!n || n >= size)
        return false;

    slashes (to);

    return true;
}

bool
fullpath (const char *path, char *to, size_t size)
{
    DWORD n = GetFullPathNameA (path, size, to, NULL);

    if (!n || n >= size || !exists (to))
        return false;

    slashes (to);

    return true;
}

bool
gofolder (const char *path)
{
    return SetCurrentDirectoryA (path);
}

bool
isabsolute (const char *path)
{
    return *path == '/' || (*path && path[1] == ':');
}

void
slashes (char *path)
{
    for (; *path; path++)
        if (*path == '\\')
            *path = '/';
}

/* The system.  */

const char *
ownpath (void)
{
    static char path[4096];

    if (!path[0])
    {
        DWORD n = GetModuleFileNameA (NULL, path, sizeof path);

        path[n < sizeof path ? n : 0] = 0;
        slashes (path);
    }

    return path[0] ? path : NULL;
}

const char *
homefolder (void)
{
    static char home[4096];
    const char *named = getenv ("HOME");

    named = named ? named : getenv ("USERPROFILE");

    if (!named || snprintf (home, sizeof home, "%s", named) >= (int)sizeof home)
        return NULL;

    slashes (home);

    return home;
}

const char *
systemroot (void)
{
    static char root[4096];
    const char *named = getenv ("MSYSTEM_PREFIX"), *own = ownpath ();

    if (root[0])
        return root;

    /* Or the toolchain that `melo` is in, or where MSYS2 puts it.  */
    if (named && *named)
        snprintf (root, sizeof root, "%s", named);
    else if (own)
        snprintf (root, sizeof root, "%.*s/..", (int)(strrchr (own, '/') - own),
                  own);

    slashes (root);

    char first[4200];

    snprintf (first, sizeof first, "%s/lib/crt2.o", root);

    if (!exists (first))
        strcpy (root, "C:/msys64/ucrt64");

    return root;
}

unsigned
processors (void)
{
    DWORD_PTR mine, all;

    if (!GetProcessAffinityMask (GetCurrentProcess (), &mine, &all) || !mine)
        return 1;

    return __builtin_popcountll (mine);
}

double
now (void)
{
    LARGE_INTEGER t, f;

    QueryPerformanceCounter (&t);
    QueryPerformanceFrequency (&f);

    return t.QuadPart * 1e3 / f.QuadPart;
}

int64_t
walltime (void)
{
    FILETIME t;

    GetSystemTimeAsFileTime (&t);

    return nanos (t);
}

long
peakmemory (void)
{
    PROCESS_MEMORY_COUNTERS use = { 0 };

    GetProcessMemoryInfo (GetCurrentProcess (), &use, sizeof use);

    return use.PeakWorkingSetSize / 1024;
}

long
processid (void)
{
    return GetCurrentProcessId ();
}

void
setvariable (const char *name, const char *value)
{
    _putenv_s (name, value ? value : "");
}

/* Libraries.  */

void *
openlibrary (const char *path)
{
    return LoadLibraryA (path);
}

void *
openshared (const char *name, const char *version)
{
    /* MinGW puts `lib` before most names, and others do not.  */
    static const char *const forms[2][3]
        = { { "lib%s.dll", "%s.dll" }, { "lib%s-%s.dll", "%s-%s.dll" } };
    void *library = NULL;

    for (const char *const *form = forms[version != NULL]; !library && *form;
         form++)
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
    return (void *)GetProcAddress (library, name);
}

const char *
libraryerror (void)
{
    static char text[512];
    DWORD code = GetLastError ();
    DWORD n = FormatMessageA (FORMAT_MESSAGE_FROM_SYSTEM
                                  | FORMAT_MESSAGE_IGNORE_INSERTS,
                              NULL, code, 0, text, sizeof text, NULL);

    while (n && text[n - 1] <= ' ')
        text[--n] = 0;

    if (!n)
        snprintf (text, sizeof text, "error %lu of Windows", code);

    return text;
}

/* Threads.  */

/* What a new thread runs.  */
static unsigned __stdcall
runthread (void *run)
{
    ((void *(*) (void *))run) (NULL);

    return 0;
}

bool
onthreads (unsigned n, size_t stack, void *(*run) (void *))
{
    HANDLE threads[n];
    unsigned started = 0;

    while (started < n)
    {
        /* The stack is only reserved, as it is on Linux.  */
        threads[started]
            = (HANDLE)_beginthreadex (NULL, stack, runthread, (void *)run,
                                      STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);

        if (!threads[started])
            break;

        started++;
    }

    for (unsigned i = 0; i < started; i++)
    {
        WaitForSingleObject (threads[i], INFINITE);
        CloseHandle (threads[i]);
    }

    return started == n;
}

void
inback (void *(*run) (void *))
{
    HANDLE thread
        = (HANDLE)_beginthreadex (NULL, 0, runthread, (void *)run, 0, NULL);

    if (thread)
        CloseHandle (thread);
}

static SRWLOCK locks[numlocks] = { SRWLOCK_INIT, SRWLOCK_INIT, SRWLOCK_INIT };

void
takelock (enum mutex which)
{
    AcquireSRWLockExclusive (locks + which);
}

void
droplock (enum mutex which)
{
    ReleaseSRWLockExclusive (locks + which);
}

/* Programs.  */

/* Add the word X to the command line at AT, quoted as programs of Windows read
   it: backslashes only count before a quote.  Return its new end.  */
static char *
quote (char *at, const char *x)
{
    bool isplain = *x && !x[strcspn (x, " \t\n\v\"")];
    size_t slash = 0;

    if (isplain)
    {
        size_t n = strlen (x);

        memcpy (at, x, n + 1);

        return at + n;
    }

    *at++ = '"';

    for (;; x++)
    {
        if (*x == '\\')
        {
            slash++;
            *at++ = '\\';
            continue;
        }

        /* Those before a quote, also the last one, are doubled.  */
        if (!*x || *x == '"')
        {
            memset (at, '\\', slash);
            at += slash;
        }

        if (!*x)
            break;

        if (*x == '"')
            *at++ = '\\';

        slash = 0;
        *at++ = *x;
    }

    *at++ = '"';
    *at = 0;

    return at;
}

const char *
startchild (struct child *child, char *const *args, FILE *out)
{
    size_t size = 1;

    for (int i = 0; args[i]; i++)
        size += 2 * strlen (args[i]) + 3;

    char *line = malloc (size), *at = line;

    if (!line)
        return "there is no memory";

    for (int i = 0; args[i]; i++)
    {
        if (i)
            *at++ = ' ';

        at = quote (at, args[i]);
        *at = 0;
    }

    STARTUPINFOA how = { .cb = sizeof how };
    PROCESS_INFORMATION made;
    HANDLE to = NULL;

    if (out)
    {
        DuplicateHandle (
            GetCurrentProcess (), (HANDLE)_get_osfhandle (_fileno (out)),
            GetCurrentProcess (), &to, 0, TRUE, DUPLICATE_SAME_ACCESS);
        how.dwFlags = STARTF_USESTDHANDLES;
        how.hStdInput = GetStdHandle (STD_INPUT_HANDLE);
        how.hStdOutput = how.hStdError = to;
    }

    bool good = CreateProcessA (NULL, line, NULL, NULL, TRUE, 0, NULL, NULL,
                                &how, &made);
    const char *why = good ? NULL : libraryerror ();

    free (line);

    if (to)
        CloseHandle (to);

    if (!good)
        return why;

    CloseHandle (made.hThread);
    child->id = (intptr_t)made.hProcess;

    return NULL;
}

/* What `abort` of the newer library for C ends with.  */
#define stopped 0xc0000409u

uint32_t
waitfor (const struct child *all, uint32_t n, struct outcome *end)
{
    HANDLE handles[mostchildren];
    DWORD status = 1;

    for (uint32_t i = 0; i < n; i++)
        handles[i] = (HANDLE)all[i].id;

    DWORD i
        = WaitForMultipleObjects (n, handles, FALSE, INFINITE) - WAIT_OBJECT_0;

    if (i >= n)
        i = 0;

    GetExitCodeProcess (handles[i], &status);
    CloseHandle (handles[i]);

    /* A fault ends with a number that has its highest bits set.  */
    end->status = status >= 0xc0000000u ? -1 : (int)status;
    end->isabort = status == stopped;

    return i;
}

const char *
runinstead (char *const *args)
{
    struct child child;
    struct outcome end;
    const char *why = startchild (&child, args, NULL);

    if (why)
        return why;

    waitfor (&child, 1, &end);
    endnow (end.status < 0 ? 1 : end.status);
}
