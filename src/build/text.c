/* text.c - The texts of failed checks.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A text has the line of its check.  If units had these, one more line at the
   start of a file would change all units behind it.  So a unit only knows the
   number of a check in its function, and all texts are in one object file.  For
   the usual processors it is so simple that this writes it without LLVM.

   For each function there is a symbol, and behind it the places of its texts:
   text K is from number K to number K + 1.  */

#include "build/unit.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef __typeof__ (((texts_t *)0)->data) bytes_t;

/* Add SIZE bytes to B and return where they are.  */
static uint32_t
add (bytes_t *b, const void *from, size_t size)
{
    uint32_t at = b->n;

    while (b->cap - b->n < size)
        b->at = grow (b->at, &b->cap, 1);

    if (size)
        memcpy (b->at + at, from, size);

    b->n += size;

    return at;
}

/* Add zeros to B up to a multiple of 8.  */
static void
fill (bytes_t *b)
{
    while (b->n % 8)
        push (b, 0);
}

const char *stdplace;

/* Return PATH without the folder of the standard casks, which only makes a
   program larger, and another one on each computer.  */
static const char *
shortof (const char *path)
{
    size_t n = stdplace ? strlen (stdplace) : 0;

    return n && !strncmp (path, stdplace, n) && path[n] == '/' ? path + n + 1
                                                               : path;
}

/* Add the texts of function I to DATA.  Return how many places come first, or 0
   if it has none.  */
static uint32_t
texts (bytes_t *data, inst_t i)
{
    const mir_t *m = F (i)->mir;
    nums_t ends = { 0 };
    bytes_t all = { 0 };

    push (&ends, 0);

    eachblock (number, m)
    {
        const block_t *b = m->blocks.at + number;

        eachstmt (s, b)
        {
            if (s->check != x_checked)
                continue;

            char line[1024];
            const char *text = reasonof (m, s);
            int n;

            if (s->pos)
            {
                uint32_t at, column;
                const file_t *f = fileat (s->pos, &at, &column);

                n = snprintf (line, sizeof line, "%s:%u:%u: %s\n",
                              shortof (f->path), at, column, text);
            }
            else
                n = snprintf (line, sizeof line, "%s\n", text);

            add (&all, line, n < (int)sizeof line ? n : (int)sizeof line - 1);
            push (&ends, all.n);
        }
    }

    for (uint32_t k = 0; k < ends.n && ends.n > 1; k++)
    {
        /* From where this number itself is, so one address tells all.  */
        uint32_t at = ends.at[k] + (ends.n - k) * sizeof at;

        add (data, &at, sizeof at);
    }

    add (data, all.at, all.n);

    uint32_t n = ends.n > 1 ? ends.n : 0;

    vecdrop (&all);
    vecdrop (&ends);

    return n;
}

/* Return the object file with T as ELF of 64 bits.  */
static bytes_t
elf (const texts_t *t)
{
    enum
    {
        x_null,
        x_data,
        x_symbols,
        x_names,
        x_stack,
        x_count
    };

    static const char sections[]
        = "\0.rodata\0.symtab\0.strtab\0.note.GNU-stack";
    bytes_t symbols = { 0 }, names = { 0 }, file = { 0 };

    add (&names, sections, sizeof sections);
    add (&symbols, &(Elf64_Sym){ 0 }, sizeof (Elf64_Sym));

    for (uint32_t k = 0; k < t->marks.n; k++)
    {
        const mark_t *x = t->marks.at + k;
        Elf64_Sym s = { .st_name = add (&names, x->name, strlen (x->name) + 1),
                        .st_info = ELF64_ST_INFO (STB_GLOBAL, STT_OBJECT),
                        .st_other = STV_HIDDEN,
                        .st_shndx = x_data,
                        .st_value = x->at,
                        .st_size = x->size };

        add (&symbols, &s, sizeof s);
    }

    Elf64_Ehdr head = {
        .e_ident = { ELFMAG0, ELFMAG1, ELFMAG2, ELFMAG3, ELFCLASS64,
                     ELFDATA2LSB, EV_CURRENT },
        .e_type = ET_REL,
        .e_machine = target.object,
        .e_version = EV_CURRENT,
        .e_ehsize = sizeof head,
        .e_shentsize = sizeof (Elf64_Shdr),
        .e_shnum = x_count,
        .e_shstrndx = x_names,
    };
    Elf64_Shdr list[x_count] = {
        [x_data] = { .sh_name = 1,
                     .sh_type = SHT_PROGBITS,
                     .sh_flags = SHF_ALLOC,
                     .sh_size = t->data.n,
                     .sh_addralign = 4 },
        [x_symbols] = { .sh_name = 9,
                        .sh_type = SHT_SYMTAB,
                        .sh_size = symbols.n,
                        .sh_link = x_names,
                        .sh_info = 1,
                        .sh_addralign = 8,
                        .sh_entsize = sizeof (Elf64_Sym) },
        [x_names] = { .sh_name = 17,
                      .sh_type = SHT_STRTAB,
                      .sh_size = names.n,
                      .sh_addralign = 1 },
        [x_stack]
        = { .sh_name = 25, .sh_type = SHT_PROGBITS, .sh_addralign = 1 },
    };

    add (&file, &head, sizeof head);
    list[x_data].sh_offset = add (&file, t->data.at, t->data.n);
    fill (&file);
    list[x_symbols].sh_offset = add (&file, symbols.at, symbols.n);
    list[x_names].sh_offset = add (&file, names.at, names.n);
    list[x_stack].sh_offset = file.n;
    fill (&file);
    head.e_shoff = add (&file, list, sizeof list);
    memcpy (file.at, &head, sizeof head);

    vecdrop (&symbols);
    vecdrop (&names);

    return file;
}

texts_t
textsof (const nums_t *all)
{
    texts_t t = { 0 };

    for (uint32_t k = 0; k < all->n; k++)
    {
        while (t.data.n % 4)
            push (&t.data, 0);

        uint32_t at = t.data.n, n = texts (&t.data, all->at[k]);

        if (n)
            push (&t.marks, (mark_t){ mangled ('p', F (all->at[k])->name), at,
                                      t.data.n - at, n });
    }

    return t;
}

char *
writetexts (const texts_t *t)
{
    bytes_t file = { 0 };
    char *made;
    size_t size;
    bool issimple
        = target.format == f_elf && target.word == 8 && !target.isbig
          && (target.object == EM_X86_64 || target.object == EM_AARCH64);

    if (issimple)
    {
        file = elf (t);
        made = file.at;
        size = file.n;
    }
    else
    {
        startllvm ();
        w.texts (t, &made, &size);
    }

    lemkey_t key = { 0 };

    keyadd (&key, made, size);

    char *path = cachepath (key, "obj");

    if (!cachehas (path) && !writeall (path, made, size))
        die ("cannot write %s", path);

    if (!issimple)
        free (made);

    vecdrop (&file);

    return path;
}
