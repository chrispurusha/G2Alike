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
// Notes: Docs/code-notes/blockLibrary.c.md - "// notes §k" refers there.

// notes §1

#include <dirent.h>
#include <sys/stat.h>

#include "sysIncludes.h"
#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "globalVars.h"
#include "utils.h"
#include "misc.h"
#include "slotSets.h"
#include "blockLibrary.h"

#define LIBRARY_MAX_BLOCKS       (1024)
#define LIBRARY_MAX_DEPTH        (4)
#define LIBRARY_MAX_ENTRIES      (8192)            // a folder chosen by mistake must not hold the editor up
#define LIBRARY_MAX_FILE_SIZE    (256 * 1024)
#define SECTION_MAX              (0xFFFF)
#define FAVOURITES_FILE          "favourites.txt"

static tBlock * sBlocks;
static uint32_t sCount;
static uint32_t sEntries;
static bool     sFull;
static char     sRoot[FILE_PATH_SIZE];     // the blocks folder as last scanned

uint32_t block_library_count(void) {
    return sCount;
}

const tBlock * block_library_get(uint32_t index) {
    return (index < sCount) ? &sBlocks[index] : NULL;
}

bool block_library_full(void) {
    return sFull;
}

static size_t extension_at(const char * name) {
    size_t length = strlen(name);

    if ((length > 5u) && ((strcasecmp(name + length - 5u, ".pch2") == 0) || (strcasecmp(name + length - 5u, ".pchx") == 0))) {
        return length - 5u;
    }
    return 0;
}

// By name without the extension: a block saved with an engine-only module in it becomes a .pchx
int32_t block_library_find(const char * path) {
    size_t stem = extension_at(path);

    for (uint32_t i = 0; (i < sCount) && (stem > 0); i++) {
        if ((extension_at(sBlocks[i].path) == stem) && (strncmp(sBlocks[i].path, path, stem) == 0)) {
            return (int32_t)i;
        }
    }

    return -1;
}

static uint8_t * read_whole(const char * path, size_t limit, size_t * size) {
    FILE *    file = fopen(path, "rb");
    uint8_t * buff = NULL;
    long      len  = 0;

    if (file == NULL) {
        return NULL;
    }

    if ((fseek(file, 0, SEEK_END) == 0) && ((len = ftell(file)) >= 0) && ((size_t)len <= limit) && (fseek(file, 0, SEEK_SET) == 0)) {
        buff = (uint8_t *)calloc(1, (size_t)len + 1u);

        if ((buff != NULL) && (fread(buff, 1, (size_t)len, file) != (size_t)len)) {
            free(buff);
            buff = NULL;
        }
    }
    fclose(file);
    *size = (size_t)len;
    return buff;
}

// One of the file's sections: where it starts (its type byte) and the length of what follows its 3 byte header
static bool find_section(const uint8_t * buff, size_t body, size_t end, uint8_t type, uint32_t skip, size_t * at, size_t * length) {
    size_t p = body;

    while ((p + 3u) <= end) {
        size_t n = ((size_t)buff[p + 1u] << 8) | buff[p + 2u];

        if ((p + 3u + n) > end) {
            return false;
        }

        if ((buff[p] == type) && (skip-- == 0u)) {
            *at     = p;
            *length = n;
            return true;
        }
        p += 3u + n;
    }
    return false;
}

static uint32_t modules_in(const uint8_t * buff, size_t body, size_t end) {
    size_t at     = 0;
    size_t length = 0;

    for (uint32_t list = 0; list < 2u; list++) {
        if (find_section(buff, body, end, SUB_RESPONSE_MODULE_LIST, list, &at, &length) && (length >= 2u)) {
            // 2 bits of area, 8 of count
            uint32_t count = ((uint32_t)(buff[at + 3u] & 0x3Fu) << 2) | (buff[at + 4u] >> 6);

            if (count > 0u) {
                return count;
            }
        }
    }

    return 0;
}

// notes §2 - "[key: value]", one of the keys these files share
static bool header_line(const char * line, size_t length, const char ** key, size_t * keyLength) {
    static const char *const kKeys[] = {"author", "license", "source", "tags", "assignments"};

    while ((length > 0u) && ((line[length - 1u] == ' ') || (line[length - 1u] == '\r'))) {
        length--;
    }

    if ((length < 3u) || (line[0] != '[') || (line[length - 1u] != ']')) {
        return false;
    }

    for (uint32_t k = 0; k < (sizeof(kKeys) / sizeof(kKeys[0])); k++) {
        size_t n = strlen(kKeys[k]);

        if ((length > (n + 2u)) && (strncmp(line + 1, kKeys[k], n) == 0) && (line[n + 1u] == ':')) {
            *key       = kKeys[k];
            *keyLength = length;
            return true;
        }
    }

    return false;
}

static void trim(char * text) {
    size_t start = strspn(text, " \t\r\n");
    size_t end   = strlen(text);

    while ((end > start) && (strchr(" \t\r\n", text[end - 1u]) != NULL)) {
        end--;
    }
    memmove(text, text + start, end - start);
    text[end - start] = '\0';
}

// A line may end in \r, \n or both
static void normalise_line_ends(char * text) {
    char * out = text;

    for (const char * in = text; *in != '\0'; in++) {
        if ((in[0] == '\r') && (in[1] == '\n')) {
            continue;
        }
        *out++ = (*in == '\r') ? '\n' : *in;
    }

    *out = '\0';
}

// Returns where the free text starts
static const char * take_header(const char * text, char * tags, size_t tagsSize) {
    while (*text != '\0') {
        size_t       length    = strcspn(text, "\n");
        const char * key       = NULL;
        size_t       keyLength = 0;

        if (!header_line(text, length, &key, &keyLength)) {
            break;
        }

        if ((strcmp(key, "tags") == 0) && (tags != NULL)) {
            snprintf(tags, tagsSize, "%.*s", (int)(keyLength - 7u), text + 6);    // between "[tags:" and "]"
            trim(tags);
        }
        text += length + ((text[length] == '\n') ? 1u : 0u);
    }
    return text;
}

static bool open_block(const char * path, uint8_t ** buff, size_t * size, size_t * body) {
    int64_t at   = 0;
    uint8_t type = 0;

    *buff = read_whole(path, LIBRARY_MAX_FILE_SIZE, size);

    if ((*buff == NULL) || !file_image_body(*buff, (int64_t)*size, &at, &type) || (type != 0)) {
        free(*buff);
        *buff = NULL;
        return false;
    }
    *body = (size_t)at;
    return true;
}

static void read_block(tBlock * block) {
    uint8_t * buff   = NULL;
    size_t    size   = 0;
    size_t    body   = 0;
    size_t    at     = 0;
    size_t    length = 0;

    if (!open_block(block->path, &buff, &size, &body)) {
        return;
    }
    block->readable    = true;
    block->moduleCount = modules_in(buff, body, size - 2u);

    if (find_section(buff, body, size - 2u, SUB_RESPONSE_PATCH_NOTES, 0, &at, &length)) {
        char * text = (char *)calloc(1, length + 1u);

        if (text != NULL) {
            memcpy(text, buff + at + 3u, length);
            normalise_line_ends(text);
            COPY_STRING(block->notes, take_header(text, block->tags, sizeof(block->tags)));
            trim(block->notes);
            free(text);
        }
    }
    free(buff);
}

static void scan_folder(const char * folder, const char * group, uint32_t depth) {
    DIR *           dir   = opendir(folder);
    struct dirent * entry = NULL;

    if (dir == NULL) {
        return;
    }

    while (((entry = readdir(dir)) != NULL) && !sFull) {
        char        path[FILE_PATH_SIZE] = {0};
        struct stat info                 = {0};

        if ((sEntries++ >= LIBRARY_MAX_ENTRIES) || (sCount >= LIBRARY_MAX_BLOCKS)) {
            sFull = true;
            break;
        }

        if (  (entry->d_name[0] == '.') || (snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name) >= (int)sizeof(path))
           || (stat(path, &info) != 0)) {
            continue;
        }

        if (S_ISDIR(info.st_mode)) {
            char inner[BLOCK_GROUP_SIZE] = {0};

            if (  (depth < LIBRARY_MAX_DEPTH)
               && (snprintf(inner, sizeof(inner), "%s%s%s", group, (group[0] != '\0') ? "/" : "", entry->d_name) < (int)sizeof(inner))) {
                scan_folder(path, inner, depth + 1u);
            }
        } else if (extension_at(entry->d_name) > 0u) {
            tBlock * block = &sBlocks[sCount++];

            memset(block, 0, sizeof(*block));
            COPY_STRING(block->path, path);
            COPY_STRING(block->group, group);
            snprintf(block->name, sizeof(block->name), "%.*s", (int)extension_at(entry->d_name), entry->d_name);
            read_block(block);
        }
    }
    closedir(dir);
}

static int compare_blocks(const void * a, const void * b) {
    const tBlock * x     = (const tBlock *)a;
    const tBlock * y     = (const tBlock *)b;
    int            group = strcasecmp(x->group, y->group);

    return (group != 0) ? group : strcasecmp(x->name, y->name);
}

// A block as the favourites file names it: its path within the blocks folder
static const char * inner_path(const tBlock * block) {
    size_t root = strlen(sRoot);

    return (strlen(block->path) > (root + 1u)) ? (block->path + root + 1u) : block->path;
}

static void favourites_path(char * out, size_t size) {
    snprintf(out, size, "%s/%s", sRoot, FAVOURITES_FILE);
}

static char * read_favourites(void) {
    char   path[FILE_PATH_SIZE] = {0};
    size_t size                 = 0;

    favourites_path(path, sizeof(path));
    char * text                 = (char *)read_whole(path, LIBRARY_MAX_FILE_SIZE, &size);

    if (text != NULL) {
        normalise_line_ends(text);
    }
    return text;
}

static bool next_line(const char ** text, const char ** line, size_t * length) {
    if ((*text == NULL) || (**text == '\0')) {
        return false;
    }
    *line   = *text;
    *length = strcspn(*text, "\n");
    *text  += *length + (((*text)[*length] == '\n') ? 1u : 0u);
    return true;
}

static bool line_is(const char * line, size_t length, const char * text) {
    return (strlen(text) == length) && (strncmp(line, text, length) == 0);
}

void block_library_scan(void) {
    char * favourites = NULL;

    sCount     = 0;
    sEntries   = 0;
    sFull      = false;

    if (sBlocks == NULL) {
        sBlocks = (tBlock *)calloc(LIBRARY_MAX_BLOCKS, sizeof(*sBlocks));
    }
    COPY_STRING(sRoot, blocks_folder());

    if ((sBlocks == NULL) || (sRoot[0] == '\0')) {
        return;
    }
    scan_folder(sRoot, "", 0);
    qsort(sBlocks, sCount, sizeof(*sBlocks), compare_blocks);
    favourites = read_favourites();

    for (uint32_t i = 0; (i < sCount) && (favourites != NULL); i++) {
        const char * text   = favourites;
        const char * line   = NULL;
        size_t       length = 0;

        while (next_line(&text, &line, &length)) {
            sBlocks[i].favourite = sBlocks[i].favourite || line_is(line, length, inner_path(&sBlocks[i]));
        }
    }

    free(favourites);
}

static bool contains(const char * text, const char * word, size_t length) {
    for ( ; *text != '\0'; text++) {
        if (strncasecmp(text, word, length) == 0) {
            return true;
        }
    }

    return false;
}

// Every word typed has to be somewhere in the block
bool block_library_matches(const tBlock * block, const char * search) {
    while (*search != '\0') {
        size_t length = strcspn(search, " ");

        if (  (length > 0u) && !contains(block->name, search, length) && !contains(block->group, search, length)
           && !contains(block->tags, search, length) && !contains(block->notes, search, length)) {
            return false;
        }
        search += length + ((search[length] == ' ') ? 1u : 0u);
    }
    return true;
}

// notes §2 - the file's own header lines kept, its tags line replaced
static size_t build_notes(const char * old, const char * tags, const char * notes, char * out, size_t size) {
    size_t       used     = 0;
    const char * line     = NULL;
    size_t       length   = 0;
    const char * body     = take_header(old, NULL, 0);
    bool         hasTags  = false;
    bool         hasLines = false;

    while ((old < body) && next_line(&old, &line, &length)) {
        bool isTags = (strncmp(line, "[tags:", 6) == 0);

        if (isTags) {
            used += (size_t)snprintf(out + used, size - used, "[tags:%s%s]\n", (tags[0] != '\0') ? " " : "", tags);
        } else {
            used += (size_t)snprintf(out + used, size - used, "%.*s\n", (int)length, line);
        }
        hasTags  = hasTags || isTags;
        hasLines = true;
    }

    if (!hasTags && (tags[0] != '\0')) {
        used    += (size_t)snprintf(out + used, size - used, "[tags: %s]\n", tags);
        hasLines = true;
    }
    used += (size_t)snprintf(out + used, size - used, "%s%s", (hasLines && (notes[0] != '\0')) ? "\n" : "", notes);
    return used;
}

const char * block_library_set_notes(uint32_t index, const char * tags, const char * notes) {
    static const char *const kFailed                      = "The block's file could not be written.";
    uint8_t *                buff                         = NULL;
    uint8_t *                made                         = NULL;
    size_t                   size                         = 0;
    size_t                   body                         = 0;
    size_t                   at                           = 0;
    size_t                   length                       = 0;
    char *                   old                          = NULL;
    char *                   text                         = NULL;
    char                     cleanTags[BLOCK_TAGS_SIZE]   = {0};
    char                     cleanNotes[BLOCK_NOTES_SIZE] = {0};
    const char *             problem                      = kFailed;

    if (index >= sCount) {
        return kFailed;
    }
    COPY_STRING(cleanTags, tags);
    COPY_STRING(cleanNotes, notes);
    trim(cleanTags);
    trim(cleanNotes);

    if (!open_block(sBlocks[index].path, &buff, &size, &body)) {
        return "The block's file could not be read.";
    }

    if (!find_section(buff, body, size - 2u, SUB_RESPONSE_PATCH_NOTES, 0, &at, &length)) {
        at     = size - 2u;     // none yet: a section of its own at the end
        length = 0;
    }
    size_t                   tail                         = (at == (size - 2u)) ? at : (at + 3u + length);
    size_t                   textSize                     = length + sizeof(cleanTags) + sizeof(cleanNotes) + 64u;

    old  = (char *)calloc(1, length + 1u);
    text = (char *)calloc(1, textSize);
    made = (uint8_t *)calloc(1, size + textSize + 8u);

    if ((old != NULL) && (text != NULL) && (made != NULL)) {
        memcpy(old, buff + at + 3u, (at == (size - 2u)) ? 0u : length);
        normalise_line_ends(old);
        size_t n = build_notes(old, cleanTags, cleanNotes, text, textSize);

        if (n <= SECTION_MAX) {
            size_t   out  = at;
            FILE *   file = NULL;
            uint16_t crc  = 0;

            memcpy(made, buff, at);
            made[out++] = SUB_RESPONSE_PATCH_NOTES;
            made[out++] = (uint8_t)(n >> 8);
            made[out++] = (uint8_t)n;
            memcpy(made + out, text, n);
            out        += n;
            memcpy(made + out, buff + tail, (size - 2u) - tail);
            out        += (size - 2u) - tail;
            crc         = calc_crc16(made + body - 2u, (int)(out - (body - 2u)));    // from the version byte
            made[out++] = (uint8_t)(crc >> 8);
            made[out++] = (uint8_t)crc;

            file        = fopen(sBlocks[index].path, "wb");

            if (file != NULL) {
                bool written = (fwrite(made, 1, out, file) == out);

                if ((fclose(file) == 0) && written) {
                    COPY_STRING(sBlocks[index].tags, cleanTags);
                    COPY_STRING(sBlocks[index].notes, cleanNotes);
                    problem = NULL;
                }
            }
        }
    }
    free(made);
    free(text);
    free(old);
    free(buff);
    return problem;
}

// notes §3 - lines naming blocks that are not here now are kept
const char * block_library_set_favourite(uint32_t index, bool favourite) {
    char         path[FILE_PATH_SIZE] = {0};
    char *       old                  = NULL;
    const char * text                 = NULL;
    const char * line                 = NULL;
    size_t       length               = 0;
    FILE *       file                 = NULL;

    if (index >= sCount) {
        return "That block is not in the list.";
    }
    old                      = read_favourites();
    text                     = old;
    favourites_path(path, sizeof(path));
    file                     = fopen(path, "wb");

    if (file == NULL) {
        free(old);
        return "The favourites could not be written to the blocks folder.";
    }

    while (next_line(&text, &line, &length)) {
        if ((length > 0u) && !line_is(line, length, inner_path(&sBlocks[index]))) {
            fprintf(file, "%.*s\n", (int)length, line);
        }
    }

    if (favourite) {
        fprintf(file, "%s\n", inner_path(&sBlocks[index]));
    }
    fclose(file);
    free(old);
    sBlocks[index].favourite = favourite;
    return NULL;
}
