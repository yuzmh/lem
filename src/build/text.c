/* text.c - The texts of failed checks.

   Part of the LEM project, under the MIT License.
   SPDX-License-Identifier: MIT

   A text has the line of its check.  If units had these, one more line at the
   start of a file would change all units behind it.  So a unit only knows the
   number of a check in its function, and all texts are in one object file.  It
   is so simple that this writes it without LLVM.

   For each function there is a symbol, and behind it the places of its texts:
   text K is from number K to number K + 1.  */

#include "build/unit.h"
#include <elf.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef vec (char) bytes_t;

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

/* Add the texts of function I to DATA.  Return whether it has any.  */
static bool
texts (bytes_t *data, inst_t i)
{
    const mir_t *m = F (i)->mir;
    nums_t ends = { 0 };
    bytes_t all = { 0 };
    bool isany;

    push (&ends, 0);

    for (uint32_t k = 0; k < m->order.n; k++)
    {
        const block_t *b = m->blocks.at + m->order.at[k];

        for (uint32_t j = 0; j < b->stmts.n; j++)
        {
            const stmt_t *s = b->stmts.at + j;

            if (s->check != x_checked)
                continue;

            char line[1024];
            const char *text = reasons[s->why];
            int n;

            if (s->pos)
            {
                uint32_t at, column;
                const file_t *f = fileat (s->pos, &at, &column);

                n = snprintf (line, sizeof line, "%s:%u:%u: %s\n", f->path, at,
                              column, text);
            }
            else
                n = snprintf (line, sizeof line, "%s\n", text);

            add (&all, line, n < (int)sizeof line ? n : (int)sizeof line - 1);
            push (&ends, all.n);
        }
    }

    for (uint32_t k = 0; k < ends.n && ends.n > 1; k++)
    {
        uint32_t at = ends.at[k] + ends.n * sizeof at;

        add (data, &at, sizeof at);
    }

    add (data, all.at, all.n);
    isany = ends.n > 1;
    vecdrop (&all);
    vecdrop (&ends);

    return isany;
}

char *
writetexts (const nums_t *all)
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
    bytes_t data = { 0 }, symbols = { 0 }, names = { 0 }, file = { 0 };

    add (&names, sections, sizeof sections);
    add (&symbols, &(Elf64_Sym){ 0 }, sizeof (Elf64_Sym));

    for (uint32_t k = 0; k < all->n; k++)
    {
        while (data.n % 4)
            push (&data, 0);

        uint32_t at = data.n;

        if (!texts (&data, all->at[k]))
            continue;

        char *name = print ("lem.at.%s", F (all->at[k])->name);
        Elf64_Sym s = { .st_name = add (&names, name, strlen (name) + 1),
                        .st_info = ELF64_ST_INFO (STB_GLOBAL, STT_OBJECT),
                        .st_other = STV_HIDDEN,
                        .st_shndx = x_data,
                        .st_value = at,
                        .st_size = data.n - at };

        add (&symbols, &s, sizeof s);
    }

    Elf64_Ehdr head = {
        .e_ident = { ELFMAG0, ELFMAG1, ELFMAG2, ELFMAG3, ELFCLASS64,
                     ELFDATA2LSB, EV_CURRENT },
        .e_type = ET_REL,
#ifdef __aarch64__
        .e_machine = EM_AARCH64,
#else
        .e_machine = EM_X86_64,
#endif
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
                     .sh_size = data.n,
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
    list[x_data].sh_offset = add (&file, data.at, data.n);
    fill (&file);
    list[x_symbols].sh_offset = add (&file, symbols.at, symbols.n);
    list[x_names].sh_offset = add (&file, names.at, names.n);
    list[x_stack].sh_offset = file.n;
    fill (&file);
    head.e_shoff = add (&file, list, sizeof list);
    memcpy (file.at, &head, sizeof head);

    lemkey_t key = { 0 };

    keyadd (&key, file.at, file.n);

    char *path = cachepath (key, "object");

    if (!cachehas (path) && !writeall (path, file.at, file.n))
        die ("cannot write %s", path);

    vecdrop (&data);
    vecdrop (&symbols);
    vecdrop (&names);
    vecdrop (&file);

    return path;
}
