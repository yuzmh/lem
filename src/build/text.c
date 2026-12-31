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

/* Add zeros to B up to a multiple of SIZE.  */
static void
fill (chars_t *b, uint32_t size)
{
    while (b->n % size)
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
texts (chars_t *data, inst_t i)
{
    const mir_t *m = F (i)->mir;
    nums_t ends = { 0 };
    chars_t all = { 0 };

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

            addbytes (&all, line,
                      n < (int)sizeof line ? n : (int)sizeof line - 1);
            push (&ends, all.n);
        }
    }

    for (uint32_t k = 0; k < ends.n && ends.n > 1; k++)
    {
        /* From where this number itself is, so one address tells all.  */
        uint32_t at = ends.at[k] + (ends.n - k) * sizeof at;

        addbytes (data, &at, sizeof at);
    }

    addbytes (data, all.at, all.n);

    uint32_t n = ends.n > 1 ? ends.n : 0;

    vecdrop (&all);
    vecdrop (&ends);

    return n;
}

/* Return the object file with T as ELF of 64 bits.  */
static chars_t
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
    chars_t symbols = { 0 }, names = { 0 }, file = { 0 };

    addbytes (&names, sections, sizeof sections);
    addbytes (&symbols, &(Elf64_Sym){ 0 }, sizeof (Elf64_Sym));

    for (uint32_t k = 0; k < t->marks.n; k++)
    {
        const mark_t *x = t->marks.at + k;
        Elf64_Sym s
            = { .st_name = addbytes (&names, x->name, strlen (x->name) + 1),
                .st_info = ELF64_ST_INFO (STB_GLOBAL, STT_OBJECT),
                .st_other = STV_HIDDEN,
                .st_shndx = x_data,
                .st_value = x->at,
                .st_size = x->size };

        addbytes (&symbols, &s, sizeof s);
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

    addbytes (&file, &head, sizeof head);
    list[x_data].sh_offset = addbytes (&file, t->data.at, t->data.n);
    fill (&file, 8);
    list[x_symbols].sh_offset = addbytes (&file, symbols.at, symbols.n);
    list[x_names].sh_offset = addbytes (&file, names.at, names.n);
    list[x_stack].sh_offset = file.n;
    fill (&file, 8);
    head.e_shoff = addbytes (&file, list, sizeof list);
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
        fill (&t.data, 4);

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
    chars_t file = { 0 };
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

    char *path = cachefind (key, "obj");

    if (!path && !(path = cachesave (key, "obj", made, size)))
        die ("cannot write to the cache");

    if (!issimple)
        free (made);

    vecdrop (&file);

    return path;
}
