/*
 * The G2Alike application.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
// Notes: Docs/code-notes/programBanks.c.md - "// notes §k" refers there.

#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "globalVars.h"
#include "misc.h"
#include "programBanks.h"
#include "graphics.h"
#include "sysIncludes.h"

#define KIND_COUNT        (2)        // patches, performances
#define FOLDER_ENTRIES    (4096)     // a folder chosen by mistake must not hold anything up
#define MANIFEST_LINE     (1280)

typedef struct {
    char * file[KIND_COUNT][PROGRAM_BANKS_MAX][PROGRAMS_PER_BANK];
    char * folder;    // what it was read from
} tProgramBanks;

static tProgramBanks *   sBanks;
static pthread_mutex_t   sLock                  = PTHREAD_MUTEX_INITIALIZER;

static const char *const kExtension[KIND_COUNT] = {".pch2", ".prf2"};
static const char *const kManifest[KIND_COUNT]  = {"PatchBank", "PerfBank"};

static void banks_free(tProgramBanks * banks) {
    if (banks == NULL) {
        return;
    }

    for (uint32_t kind = 0; kind < KIND_COUNT; kind++) {
        for (uint32_t b = 0; b < PROGRAM_BANKS_MAX; b++) {
            for (uint32_t p = 0; p < PROGRAMS_PER_BANK; p++) {
                free(banks->file[kind][b][p]);
            }
        }
    }

    free(banks->folder);
    free(banks);
}

static bool ends_with(const char * name, const char * extension) {
    size_t length = strlen(name);
    size_t tail   = strlen(extension);

    return (length > tail) && (strcasecmp(name + length - tail, extension) == 0);
}

// "2 Lead" before "10 Lead"
static int by_name(const void * a, const void * b) {
    const unsigned char * x = (const unsigned char *)*(char *const *)a;
    const unsigned char * y = (const unsigned char *)*(char *const *)b;

    while ((*x != 0u) && (*y != 0u)) {
        if (isdigit(*x) && isdigit(*y)) {
            unsigned long nx = strtoul((const char *)x, (char **)&x, 10);
            unsigned long ny = strtoul((const char *)y, (char **)&y, 10);

            if (nx != ny) {
                return (nx < ny) ? -1 : 1;
            }
            continue;
        }

        if (tolower(*x) != tolower(*y)) {
            return tolower(*x) - tolower(*y);
        }
        x++;
        y++;
    }
    return (int)*x - (int)*y;
}

// The names in a folder in order, dot files left out; the caller frees each and the list
static uint32_t folder_names(const char * folder, char *** names) {
    DIR *           dir   = opendir(folder);
    struct dirent * entry = NULL;
    uint32_t        count = 0;

    *names = NULL;

    if (dir == NULL) {
        return 0;
    }
    *names = (char **)calloc(FOLDER_ENTRIES, sizeof(char *));

    while ((*names != NULL) && (count < FOLDER_ENTRIES) && ((entry = readdir(dir)) != NULL)) {
        if (entry->d_name[0] != '.') {
            char * copy = strdup(entry->d_name);

            if (copy != NULL) {
                (*names)[count++] = copy;
            }
        }
    }
    closedir(dir);

    if (count > 1u) {
        qsort(*names, count, sizeof(char *), by_name);
    }
    return count;
}

static void names_free(char ** names, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        free(names[i]);
    }

    free(names);
}

static void put_file(tProgramBanks * banks, uint32_t kind, uint32_t bank, uint32_t program, const char * folder, const char * name) {
    char path[FILE_PATH_SIZE] = {0};

    if (  (bank >= PROGRAM_BANKS_MAX) || (program >= PROGRAMS_PER_BANK) || (name[0] == '\0') || (banks->file[kind][bank][program] != NULL)
       || (snprintf(path, sizeof(path), "%s/%s", folder, name) >= (int)sizeof(path))) {
        return;
    }

    if (access(path, R_OK) == 0) {
        banks->file[kind][bank][program] = strdup(path);
    }
}

// notes §2 - "bank:location: file name", both from 1, one line each
static void read_manifest(tProgramBanks * banks, uint32_t kind, const char * folder, const char * name) {
    char   path[FILE_PATH_SIZE] = {0};
    char   line[MANIFEST_LINE]  = {0};
    FILE * file                 = NULL;

    snprintf(path, sizeof(path), "%s/%s", folder, name);
    file = fopen(path, "rb");

    if (file == NULL) {
        return;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        uint32_t bank     = 0;
        uint32_t location = 0;
        int      at       = 0;

        if ((sscanf(line, "%u:%u:%n", &bank, &location, &at) == 2) && (at > 0) && (bank >= 1u) && (location >= 1u)) {
            char * leaf = line + at;

            leaf                       += strspn(leaf, " ");
            leaf[strcspn(leaf, "\r\n")] = '\0';
            put_file(banks, kind, bank - 1u, location - 1u, folder, leaf);
        }
    }
    fclose(file);
}

static bool bank_used(const tProgramBanks * banks, uint32_t kind, uint32_t bank) {
    for (uint32_t p = 0; p < PROGRAMS_PER_BANK; p++) {
        if (banks->file[kind][bank][p] != NULL) {
            return true;
        }
    }

    return false;
}

static bool folder_manifests(tProgramBanks * banks, const char * folder, char ** names, uint32_t count) {
    bool any = false;

    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t kind = 0; kind < KIND_COUNT; kind++) {
            if ((strncasecmp(names[i], kManifest[kind], strlen(kManifest[kind])) == 0) && ends_with(names[i], ".pchList")) {
                read_manifest(banks, kind, folder, names[i]);
                any = true;
            }
        }
    }

    return any;
}

// A folder with no list of its own: its files in name order, in the first bank still empty
static void folder_files(tProgramBanks * banks, const char * folder, char ** names, uint32_t count) {
    for (uint32_t kind = 0; kind < KIND_COUNT; kind++) {
        uint32_t bank    = 0;
        uint32_t program = 0;

        while ((bank < PROGRAM_BANKS_MAX) && bank_used(banks, kind, bank)) {
            bank++;
        }

        for (uint32_t i = 0; (i < count) && (bank < PROGRAM_BANKS_MAX) && (program < PROGRAMS_PER_BANK); i++) {
            if (ends_with(names[i], kExtension[kind])) {
                put_file(banks, kind, bank, program++, folder, names[i]);
            }
        }
    }
}

// notes §2
static void scan(tProgramBanks * banks, const char * root) {
    char **  names  = NULL;
    uint32_t count  = folder_names(root, &names);
    bool     listed = folder_manifests(banks, root, names, count);
    bool *   done   = (bool *)calloc((size_t)count + 1u, sizeof(bool));

    // The folders with a list first: a list says which bank it is, and the rest take what is left
    for (uint32_t pass = 0; (pass < 2u) && (done != NULL); pass++) {
        if ((pass == 1u) && (listed == false)) {
            folder_files(banks, root, names, count);
        }

        for (uint32_t i = 0; i < count; i++) {
            char        path[FILE_PATH_SIZE] = {0};
            struct stat info                 = {0};

            if (  (done[i] == true) || (snprintf(path, sizeof(path), "%s/%s", root, names[i]) >= (int)sizeof(path))
               || (stat(path, &info) != 0) || !S_ISDIR(info.st_mode)) {
                continue;
            }
            char **     inside               = NULL;
            uint32_t    insideCount          = folder_names(path, &inside);

            if (pass == 0u) {
                done[i] = folder_manifests(banks, path, inside, insideCount);
            } else {
                folder_files(banks, path, inside, insideCount);
            }
            names_free(inside, insideCount);
        }
    }

    free(done);
    names_free(names, count);
}

void program_banks_read(void) {
    char            folder[FILE_PATH_SIZE] = {0};
    tProgramBanks * banks                  = NULL;
    tProgramBanks * old                    = NULL;

    COPY_STRING(folder, program_banks_folder());

    if (folder[0] != '\0') {
        banks = (tProgramBanks *)calloc(1, sizeof(tProgramBanks));
    }

    if (banks != NULL) {
        scan(banks, folder);
    }
    pthread_mutex_lock(&sLock);
    old    = sBanks;
    sBanks = banks;
    pthread_mutex_unlock(&sLock);
    banks_free(old);
}

void program_banks_choose(const char * folder) {
    save_program_banks_folder(folder);
    program_banks_read();
}

uint32_t program_banks_count(bool isPerf) {
    uint32_t count = 0;

    pthread_mutex_lock(&sLock);

    for (uint32_t b = 0; (sBanks != NULL) && (b < PROGRAM_BANKS_MAX); b++) {
        count += bank_used(sBanks, isPerf ? 1u : 0u, b) ? 1u : 0u;
    }

    pthread_mutex_unlock(&sLock);
    return count;
}

uint32_t program_banks_files(bool isPerf) {
    uint32_t count = 0;

    pthread_mutex_lock(&sLock);

    for (uint32_t i = 0; (sBanks != NULL) && (i < (PROGRAM_BANKS_MAX * PROGRAMS_PER_BANK)); i++) {
        count += (sBanks->file[isPerf ? 1 : 0][i / PROGRAMS_PER_BANK][i % PROGRAMS_PER_BANK] != NULL) ? 1u : 0u;
    }

    pthread_mutex_unlock(&sLock);
    return count;
}

bool program_banks_file(uint32_t bank, uint32_t program, bool * isPerf, char * path, size_t size) {
    bool found = false;

    if ((bank >= PROGRAM_BANKS_MAX) || (program >= PROGRAMS_PER_BANK)) {
        return false;
    }

    if ((program_banks_count(*isPerf) == 0u) && (program_banks_count(!*isPerf) > 0u)) {
        *isPerf = !*isPerf;
    }
    pthread_mutex_lock(&sLock);

    if ((sBanks != NULL) && (sBanks->file[*isPerf ? 1 : 0][bank][program] != NULL)) {
        snprintf(path, size, "%s", sBanks->file[*isPerf ? 1 : 0][bank][program]);
        found = true;
    }
    pthread_mutex_unlock(&sLock);
    return found;
}

#ifndef SYNTHLIB_PLUGIN_BUILD

#define HELD_MESSAGES     (1024)
#define CC_BANK_SELECT    (32)      // the G2's, which has no use for controller 0

static pthread_mutex_t sHoldLock = PTHREAD_MUTEX_INITIALIZER;      // everything below
static uint32_t        sHeld[HELD_MESSAGES];
static uint32_t        sHeldCount;
static bool            sHolding;
static uint32_t        sBank;
static int32_t         sAsked    = -1;                             // bank << 8 | program
static void            (*sReplay)(uint32_t word);

bool program_change_message(uint32_t word, bool ours, void (*replay)(uint32_t word)) {
    uint32_t kind  = (word >> 16) & 0xF0u;
    uint32_t data1 = (word >> 8) & 0x7Fu;
    bool     taken = false;

    pthread_mutex_lock(&sHoldLock);

    if ((ours == true) && (kind == 0xB0u) && (data1 == CC_BANK_SELECT)) {
        sBank = word & 0x7Fu;    // a CtrlRcv may still want it, so it is not taken
    } else if ((ours == true) && (kind == 0xC0u)) {
        taken = true;

        if ((device_ready() == false) && (program_banks_folder()[0] != '\0')) {   // a connected G2 has its own banks
            sAsked   = (int32_t)((sBank << 8) | data1);
            sReplay  = replay;
            sHolding = true;
        }
    }

    if ((sHolding == true) && (taken == false) && (sHeldCount < HELD_MESSAGES)) {
        sHeld[sHeldCount++] = word;
        taken               = true;
    }
    pthread_mutex_unlock(&sHoldLock);

    if (kind == 0xC0u) {
        wake_glfw();
    }
    return taken;
}

void program_change_tick(void ( *load )(const char * path)) {
    char     path[FILE_PATH_SIZE] = {0};
    bool     isPerf               = (gGlobalSettings.perfMode == 1);
    int32_t  asked                = -1;
    uint32_t next                 = 0;

    void     (*replay)(uint32_t) = NULL;

    pthread_mutex_lock(&sHoldLock);
    asked  = sAsked;
    sAsked = -1;
    replay = sReplay;
    pthread_mutex_unlock(&sHoldLock);

    if (asked < 0) {
        return;
    }

    if (program_banks_file((uint32_t)asked >> 8, (uint32_t)asked & 0x7Fu, &isPerf, path, sizeof(path))) {
        load(path);
    }

    // What came meanwhile, in order, and what comes while that is played
    for (bool more = true; more == true;) {
        uint32_t word = 0;

        pthread_mutex_lock(&sHoldLock);
        more = (sAsked < 0) && (next < sHeldCount);

        if (more == true) {
            word = sHeld[next++];
        } else if (sAsked < 0) {
            sHeldCount = 0;
            sHolding   = false;
        } else {
            memmove(sHeld, sHeld + next, (size_t)(sHeldCount - next) * sizeof(sHeld[0]));   // another program came
            sHeldCount -= next;
        }
        pthread_mutex_unlock(&sHoldLock);

        if (more == true) {
            replay(word);
        }
    }
}

#endif // SYNTHLIB_PLUGIN_BUILD
