/* unix.h - What `unix.c` shares with the file for one system.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_UNIX_H
#define MELO_UNIX_H

#include "host/host.h"

/* What the process was started as.  */
extern const char *startname;

/* The files that a library NAME can be, and those of a VERSION of it, as
   formats up to a NULL.  */
extern const char *const libraryforms[2][4];

#endif /* MELO_UNIX_H */
