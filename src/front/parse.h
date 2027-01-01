/* parse.h - What the parts of the parser share.

   Part of the Melo project, under the MIT License.
   SPDX-License-Identifier: MIT.  */

#ifndef MELO_PARSE_H
#define MELO_PARSE_H

#include "melo.h"

/* The state of the parser: two tokens, and the text behind them.  */
struct parser
{
    const char *cursor, *base;
    uint32_t pos;
    tok_t now, next;
    uint32_t last;  /* The end of the token before.  */
    bool nonew;     /* A `{` does not begin the fields of a struct here.  */
    bool isasm;     /* These are the arguments of asm!.  */
    bool isquote;   /* This is a quotation.  */
    bool isextern;  /* The file is not of the cask that is built.  */
    bool isoff;     /* The last attributes had a `when` that does not hold.  */
    uint32_t depth; /* How deep trees are nested.  */
    nums_t stack;   /* The parts of lists that are not complete.  */
    nums_t *some;   /* In a parameter: what `impl` there adds to the <>.  */
};

extern struct parser p;

/* Deeper trees could take the whole stack of the compiler.  */
#define mostdepth 256

/* Return a list of the parts since START, and forget them.  */
list_t since (uint32_t start);

/* Move to the next token.  */
void nexttoken (void);

/* Return the text of the token T.  */
const char *tokentext (tok_t t);

/* Fail because WANT is missing.  */
void missing (const char *want);

/* Return whether the token is KIND, and pass it if it is.  */
bool accept (uint8_t kind);

/* Pass a token of KIND, which is written as WANT.  */
void expect (uint8_t kind, const char *want);

/* Pass a name and return it.  WHAT tells what it is for.  */
sym_t readname (const char *what);

/* Pass what follows `$` and return a tree that stands for it.  */
node_t splice (void);

/* Return whether the token is this NAME.  */
bool isword (sym_t name);

/* Return whether a type begins here with `dyn`, which is a name as well.  */
bool isobject (void);

/* Go one level deeper.  */
void deeper (void);

/* Push what READ returns until the token END, which is written as WANT, with
   commas between.  Return whether a comma came last.  */
bool readseq (node_t (*read) (void), uint8_t end, const char *want);

/* Return the reference to what OF reads, behind `&`, `&mut` or `&&`.  */
node_t readref (node_t (*of) (void));

/* Return the arguments up to `>`: types, or numbers.  */
list_t readargs_ (void);

/* Return a path.  In an expression, arguments need `::` before them.  */
node_t readpath (bool istype);

/* Return the attributes here: `#[...]`, or `#![...]` for inner ones.  */
list_t readattrs (bool isinner);

/* Fail unless the attributes ATTRS are only `when`.  */
void onlywhen (list_t attrs);

/* Return whether the condition N of a `when` holds.  */
bool isgiven (node_t n);

node_t readtype (void);

/* Return the bounds here, with `+` between them.  FIRST is one that is read
   already, or 0.  */
list_t readbounds (node_t first);

/* Return `name: X`, or only `name`, up to the token END.  X is a value or a
   pattern.  OPEN gets whether the list ends with `..`.  */
list_t inits (bool ispattern, bool *open);

/* Return a number, a text or a word in a pattern.  */
node_t readliteral (void);

node_t readpattern (void);

/* Report it if two parameters, items or names of patterns in the list L are the
   same, and return it.  */
list_t differing (list_t l);

/* Return a pattern whose names differ, and that is no part of another one.  */
node_t wholepattern (void);

/* Return the next item, or 0 if an attribute leaves it out.  If ONLY is not 0,
   it has to be a function or begin with the token ONLY.  */
node_t readitem (uint8_t only);

/* Return whether an item of a block begins here, and read it behind its
   attributes ATTRS.  */
bool isitem (void);
node_t itemwith (list_t attrs, uint8_t only);

/* The same without `|`.  */
node_t onepattern (void);

/* Return values with commas between them, up to the token END.  */
list_t readvalues (uint8_t end, const char *want);

/* Return the arguments of a macro, up to `)`: values or types.  */
list_t readtrees (void);

node_t readexpr (void);

node_t readblock (void);

#endif /* MELO_PARSE_H */
