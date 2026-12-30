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
// Notes: Docs/code-notes/patchWrite.c.md - "// notes §k" refers there.

// notes §1

#include "sysIncludes.h"
#include "defs.h"
#include "types.h"
#include "utils.h"
#include "protocol.h"
#include "dataBase.h"
#include "globalVars.h"
#include "patchWrite.h"
#include "moduleResourcesAccess.h"
#include "nordSample.h"

#include <errno.h>
#include <stdatomic.h>
#include <sys/stat.h>

#if defined (_WIN32)
#include <io.h>
#include <windows.h>
#elif defined (__APPLE__)
#include <copyfile.h>
#endif

#define SAVE_PATH_MAX     (2048)

#define PCHX_EXTENSION    ".pchx"
#define PCH2_EXTENSION    ".pch2"
#define PRFX_EXTENSION    ".prfx"
#define PRF2_EXTENSION    ".prf2"

static bool has_suffix(const char * text, const char * suffix) {
    size_t length = strlen(text);
    size_t tail   = strlen(suffix);

    return (length >= tail) && (strcasecmp(text + length - tail, suffix) == 0);
}

// notes §2 - does this slot hold anything a .pch2 cannot carry?
bool slot_has_engine_only_modules(uint32_t slot) {
    for (uint32_t l = 0; l < (uint32_t)locationMorph; l++) {
        for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
            tModule * module = get_module_slot(slot, l, i);

            if ((module != NULL) && module->active && module_is_engine_only(module->type)) {
                return true;
            }

            // moduleResourcesAccess.c notes §7 - or a setting only the engine has, in any variation
            for (uint32_t v = 0; (module != NULL) && module->active && (v < NUM_VARIATIONS); v++) {
                for (uint32_t p = 0; p < module->actualParamCount; p++) {
                    if (param_value_is_engine_only(module->type, p, module->param[v][p].value)) {
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

// notes §4 - the same answer, worked out again only when a module or a 2-Out's To has changed
bool slot_shows_not_g2(uint32_t slot) {
    if (slot >= MAX_SLOTS) {
        return false;
    }
    tNotG2Cache * cache = &gNotG2Cache[slot];
    uint32_t      gen   = gModuleLayoutGen[slot] + 1u;    // + 1: a zeroed cache has never been built

    if (cache->builtFor != gen) {
        cache->builtFor = gen;
        cache->answer   = slot_has_engine_only_modules(slot);
    }
    return cache->answer;
}

// notes §2 - the name a patch is saved under: .pchx when it holds engine-only modules
const char * patch_save_path(uint32_t slot, const char * path, char * out, size_t outSize) {
    if (!slot_has_engine_only_modules(slot) || has_suffix(path, PCHX_EXTENSION)) {
        return path;
    }
    size_t stem = strlen(path) - (has_suffix(path, PCH2_EXTENSION) ? strlen(PCH2_EXTENSION) : 0u);

    snprintf(out, outSize, "%.*s%s", (int)stem, path, PCHX_EXTENSION);
    return out;
}

// notes §3 - the name a performance is saved under: .prfx when any slot holds what only the engine has
const char * perf_save_path(const char * path, char * out, size_t outSize) {
    bool   engineOnly = false;

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        engineOnly = engineOnly || slot_has_engine_only_modules(slot);
    }

    if (!engineOnly || has_suffix(path, PRFX_EXTENSION)) {
        return path;
    }
    size_t stem       = strlen(path) - (has_suffix(path, PRF2_EXTENSION) ? strlen(PRF2_EXTENSION) : 0u);

    snprintf(out, outSize, "%.*s%s", (int)stem, path, PRFX_EXTENSION);
    return out;
}

// notes §3 - a performance header's Sample= lines (slot, area, module, path), read back after the slots are parsed
void perf_engine_only_header_apply(const uint8_t * header, size_t length) {
    const uint8_t * zero = memchr(header, 0, length);
    size_t          at   = 0;

    length = (zero != NULL) ? (size_t)(zero - header) : length;

    while (at < length) {
        size_t   end                          = at;

        while ((end < length) && (header[end] != '\r') && (header[end] != '\n')) {
            end++;
        }
        char     line[SAMPLER_PATH_SIZE + 32] = {0};
        size_t   n                            = end - at;
        char     slot[2]                      = {0};
        char     area[4]                      = {0};
        unsigned index                        = 0;
        unsigned preset                       = 0;
        int      used                         = 0;

        snprintf(line, sizeof(line), "%.*s", (int)((n < (sizeof(line) - 1u)) ? n : (sizeof(line) - 1u)), (const char *)header + at);

        if (  (sscanf(line, "Sample=%1[A-D],%2[A-Z],%u,%n", slot, area, &index, &used) == 3) && (used > 0)
           && (index < MAX_NUM_MODULES)) {
            tModuleKey key = {0};

            key.slot     = (uint32_t)(slot[0] - 'A');
            key.location = (strcmp(area, "FX") == 0) ? (uint32_t)locationFx : (uint32_t)locationVa;
            key.index    = index;
            sampler_file_set(key, line + used);
            (void)nord_sample_get(line + used, 0);
        } else if (  (sscanf(line, "SamplePreset=%1[A-D],%2[A-Z],%u,%u", slot, area, &index, &preset) == 4)
                  && (index < MAX_NUM_MODULES)) {
            tModuleKey key = {0};

            key.slot     = (uint32_t)(slot[0] - 'A');
            key.location = (strcmp(area, "FX") == 0) ? (uint32_t)locationFx : (uint32_t)locationVa;
            key.index    = index;
            sampler_preset_set(key, preset);   // notes §2 - after its Sample= line, which starts it at 0
            (void)nord_sample_get(sampler_file(key), preset);
        }
        at = end + 1u;
    }
}

// notes §2 - the header's Sample= lines, read back after the binary has been parsed into the slot
void engine_only_header_apply(uint32_t slot, const uint8_t * header, size_t length) {
    const uint8_t * zero = memchr(header, 0, length);   // the text header ends at the first zero
    size_t          at   = 0;

    length = (zero != NULL) ? (size_t)(zero - header) : length;

    while (at < length) {
        size_t   end                          = at;

        while ((end < length) && (header[end] != '\r') && (header[end] != '\n') && (header[end] != '\0')) {
            end++;
        }
        char     line[SAMPLER_PATH_SIZE + 32] = {0};
        size_t   n                            = end - at;
        char     area[4]                      = {0};
        unsigned index                        = 0;
        unsigned preset                       = 0;
        int      used                         = 0;

        snprintf(line, sizeof(line), "%.*s", (int)((n < (sizeof(line) - 1u)) ? n : (sizeof(line) - 1u)), (const char *)header + at);

        if ((sscanf(line, "Sample=%2[A-Z],%u,%n", area, &index, &used) == 2) && (used > 0) && (index < MAX_NUM_MODULES)) {
            tModuleKey key = {0};

            key.slot     = slot;
            key.location = (strcmp(area, "FX") == 0) ? (uint32_t)locationFx : (uint32_t)locationVa;
            key.index    = index;
            sampler_file_set(key, line + used);
            (void)nord_sample_get(line + used, 0);   // notes §2 - read now: the face can say if it failed
        } else if ((sscanf(line, "SamplePreset=%2[A-Z],%u,%u", area, &index, &preset) == 3) && (index < MAX_NUM_MODULES)) {
            tModuleKey key = {0};

            key.slot     = slot;
            key.location = (strcmp(area, "FX") == 0) ? (uint32_t)locationFx : (uint32_t)locationVa;
            key.index    = index;
            sampler_preset_set(key, preset);   // notes §2 - after its Sample= line, which starts it at 0
            (void)nord_sample_get(sampler_file(key), preset);
        }
        at = end + 1u;
    }
}

// notes §5 - the whole .pch2 image, or .pchx when `extended`, in a buffer the caller frees. NULL on failure.
uint8_t * write_patch_to_memory(uint32_t slot, bool extended, size_t * sizeOut) {
    static const char base[]   = "Version=Nord Modular G2 File Format 1\r\n"
                                 "Type=Patch\r\n"
                                 "Version=23\r\n"
                                 "Info=BUILD 320\r\n";
    size_t            headSize = sizeof(base) + (extended ? (MAX_SAMPLER_FILES * (SAMPLER_PATH_SIZE + 64u)) : 0u);   // a Sample= and a SamplePreset= line each
    char *            header   = (char *)malloc(headSize);
    size_t            headLen  = 0;
    uint32_t          bitPos   = 0;
    uint32_t          calcCrc  = 0;
    // calloc, not malloc and memset: the work buffer is large, and zeroed pages cost nothing until used
    uint8_t *         buff     = (uint8_t *)calloc(1, PATCH_FILE_SIZE);

    *sizeOut = 0;

    if ((buff == NULL) || (header == NULL)) {
        LOG_ERROR("Failed to allocate buffer\n");
        free(buff);
        free(header);
        return NULL;
    }
    headLen  = (size_t)snprintf(header, headSize, "%s", base);

    // notes §2 - a .pchx names its engine-only modules' files here, and keeps those modules below
    for (uint32_t i = 0; extended && (i < MAX_SAMPLER_FILES); i++) {
        const tSamplerFile * sample = &gSamplerFile[i];

        if (  sample->used && (sample->key.slot == slot) && (strchr(sample->path, '\r') == NULL)
           && (strchr(sample->path, '\n') == NULL) && (headLen < headSize)) {
            const char * area = (sample->key.location == (uint32_t)locationFx) ? "FX" : "VA";

            headLen += (size_t)snprintf(header + headLen, headSize - headLen, "Sample=%s,%u,%s\r\n", area,
                                        (unsigned)sample->key.index, sample->path);

            if ((sample->preset != 0u) && (headLen < headSize)) {   // notes §2 - a bank's preset, after its Sample= line
                headLen += (size_t)snprintf(header + headLen, headSize - headLen, "SamplePreset=%s,%u,%u\r\n", area,
                                            (unsigned)sample->key.index, (unsigned)sample->preset);
            }
        }
    }

    headLen  = ((headLen < headSize) ? headLen : (headSize - 1u)) + 1u; // with the terminating NUL, which the format keeps
    protocol_include_engine_only(extended);

    write_bit_stream(buff, &bitPos, 8, 23); // Version
    write_bit_stream(buff, &bitPos, 8, 0);  // Type (0 = patch, 1 = performance when we get round to implementing that)

    write_patch_descr(slot, buff, &bitPos);
    write_module_list(slot, locationVa, buff, &bitPos);
    write_module_list(slot, locationFx, buff, &bitPos);
    write_current_note_2(slot, buff, &bitPos);
    write_cable_list(slot, locationVa, buff, &bitPos);
    write_cable_list(slot, locationFx, buff, &bitPos);
    write_param_list(slot, locationMorph, buff, &bitPos, NUM_VARIATIONS);
    write_param_list(slot, locationVa, buff, &bitPos, NUM_VARIATIONS);
    write_param_list(slot, locationFx, buff, &bitPos, NUM_VARIATIONS);
    write_morph_params(slot, buff, &bitPos, NUM_VARIATIONS);
    write_knobs(slot, buff, &bitPos);
    write_controllers(slot, buff, &bitPos);
    write_param_names(slot, locationMorph, buff, &bitPos);   // protocol.c notes §27 - the morph groups' names
    write_param_names(slot, locationVa, buff, &bitPos);
    write_param_names(slot, locationFx, buff, &bitPos);
    write_module_names(slot, locationVa, buff, &bitPos);
    write_module_names(slot, locationFx, buff, &bitPos);
    write_patch_notes(slot, buff, &bitPos);
    protocol_include_engine_only(false);

    bitPos  = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(bitPos));     // Final byte alignment round-up

    calcCrc = calc_crc16(buff, BIT_TO_BYTE_ROUND_UP(bitPos));

    write_bit_stream(buff, &bitPos, 16, calcCrc);

    size_t    binLen = BIT_TO_BYTE_ROUND_UP(bitPos);

    if (binLen > ((PATCH_FILE_SIZE * 3) / 4)) {
        LOG_ERROR("Write file size > 3/4 of %d, might need to increase PATCH_FILE_SIZE\n", PATCH_FILE_SIZE);
    }
    uint8_t * image  = (uint8_t *)malloc(headLen + binLen);

    if (image != NULL) {
        memcpy(image, header, headLen);
        memcpy(image + headLen, buff, binLen);
        *sizeOut = headLen + binLen;
    }
    free(buff);
    free(header);
    return image;
}

#if defined (_WIN32)
#define PATH_BREAKS    "/\\"
#define flush_to_disk(file)    (_commit(_fileno(file)) == 0)
#define move_over(from, to)    (MoveFileExA((from), (to), MOVEFILE_REPLACE_EXISTING) != 0)
#else
#define PATH_BREAKS    "/"
#define flush_to_disk(file)    ((fsync(fileno(file)) == 0) || (errno == EINVAL) || (errno == ENOTSUP))    // a volume that has no such thing
#define move_over(from, to)    (rename((from), (to)) == 0)
#endif

static bool write_and_close(FILE * file, const void * data, size_t size) {
    bool written = (fwrite(data, 1, size, file) == size) && (fflush(file) == 0) && flush_to_disk(file);

    return (fclose(file) == 0) && written;
}

// notes §6 - all of it or none: written beside the file, then moved over it, so a failure leaves the old file whole
bool file_write_whole(const char * filepath, const void * data, size_t size) {
    static _Atomic uint32_t serial                = 0;
    char                    target[SAVE_PATH_MAX] = {0};
    char                    temp[SAVE_PATH_MAX]   = {0};
    struct stat             old                   = {0};
    size_t                  folder                = 0;

    if ((filepath == NULL) || (data == NULL) || (strlen(filepath) + 48u >= sizeof(target))) {
        return false;
    }
    snprintf(target, sizeof(target), "%s", filepath);

#if !defined (_WIN32)
    char *                  real                  = realpath(filepath, NULL);   // the file a link points at, not the link

    if ((real != NULL) && (strlen(real) + 48u < sizeof(target))) {
        snprintf(target, sizeof(target), "%s", real);
    }
    free(real);
#endif
    bool                    exists                = (stat(target, &old) == 0);

    if (exists && (access(target, W_OK) != 0)) {
        LOG_ERROR("%s is read only\n", target);
        return false;
    }

    for (size_t i = 0; target[i] != '\0'; i++) {
        folder = (strchr(PATH_BREAKS, target[i]) != NULL) ? (i + 1u) : folder;
    }

    snprintf(temp, sizeof(temp), "%.*s.g2alike-%ld-%u", (int)folder, target, (long)getpid(), (unsigned)atomic_fetch_add(&serial, 1u));

    FILE *                  file                  = fopen(temp, "wb");

    if (file == NULL) {
        // A folder nothing may be added to, holding a file that may be written: only then in place
        if (!exists || ((errno != EACCES) && (errno != EPERM))) {
            LOG_ERROR("Could not write beside %s (errno %d)\n", target, errno);
            return false;
        }
        file = fopen(target, "wb");
        return (file != NULL) && write_and_close(file, data, size);
    }
    bool                    written               = write_and_close(file, data, size);

#if !defined (_WIN32)
    if (written && exists) {
        (void)chmod(temp, old.st_mode & 07777);
#if defined (__APPLE__)
        (void)copyfile(target, temp, NULL, COPYFILE_XATTR | COPYFILE_ACL);   // its Finder tags and the like
#endif
    }
#endif

    if (written && move_over(temp, target)) {
        return true;
    }
    LOG_ERROR("Could not write %s (errno %d)\n", target, errno);
    (void)remove(temp);
    return false;
}

static int write_image_to_file(const char * filepath, uint8_t * image, size_t size) {
    bool written = (image != NULL) && file_write_whole(filepath, image, size);

    free(image);
    return written ? EXIT_SUCCESS : EXIT_FAILURE;
}

int write_database_to_file(const char * filepath, uint32_t slot) {
    size_t    size  = 0;
    uint8_t * image = write_patch_to_memory(slot, has_suffix(filepath, PCHX_EXTENSION), &size);

    return write_image_to_file(filepath, image, size);
}

// The whole .prf2 image - text header, binary, CRC - in a buffer the caller frees. NULL on failure.
// notes §3
uint8_t * write_perf_to_memory(size_t * sizeOut, bool engineOnly) {
    static const char base[]   = "Version=Nord Modular G2 File Format 1\r\n"
                                 "Type=Performance\r\n"
                                 "Version=23\r\n"
                                 "Info=BUILD 320\r\n";
    size_t            headSize = sizeof(base) + (engineOnly ? (MAX_SAMPLER_FILES * (SAMPLER_PATH_SIZE + 64u)) : 0u);   // a Sample= and a SamplePreset= line each
    char *            header   = (char *)malloc(headSize);
    size_t            headLen  = 0;
    uint32_t          bitPos   = 0;
    uint32_t          calcCrc  = 0;
    // calloc, not malloc and memset: the work buffer is large, and zeroed pages cost nothing until used
    uint8_t *         buff     = (uint8_t *)calloc(1, PERF_FILE_SIZE);

    if (sizeOut != NULL) {
        *sizeOut = 0;
    }

    if ((buff == NULL) || (header == NULL)) {
        LOG_ERROR("Memory allocation failed\n");
        free(buff);
        free(header);
        return NULL;
    }
    headLen = (size_t)snprintf(header, headSize, "%s", base);

    // notes §3 - and with what only the engine has, each Sampler's file as a .pchx names it, with its slot
    for (uint32_t i = 0; engineOnly && (i < MAX_SAMPLER_FILES); i++) {
        const tSamplerFile * sample = &gSamplerFile[i];

        if (  sample->used && (sample->key.slot < MAX_SLOTS) && (strchr(sample->path, '\r') == NULL)
           && (strchr(sample->path, '\n') == NULL) && (headLen < headSize)) {
            headLen += (size_t)snprintf(header + headLen, headSize - headLen, "Sample=%c,%s,%u,%s\r\n", (char)('A' + sample->key.slot),
                                        (sample->key.location == (uint32_t)locationFx) ? "FX" : "VA", (unsigned)sample->key.index, sample->path);

            if ((sample->preset != 0u) && (headLen < headSize)) {   // notes §3 - a bank's preset, after its Sample= line
                headLen += (size_t)snprintf(header + headLen, headSize - headLen, "SamplePreset=%c,%s,%u,%u\r\n",
                                            (char)('A' + sample->key.slot), (sample->key.location == (uint32_t)locationFx) ? "FX" : "VA",
                                            (unsigned)sample->key.index, (unsigned)sample->preset);
            }
        }
    }

    headLen = ((headLen < headSize) ? headLen : (headSize - 1u)) + 1u; // with the terminating NUL, which the format keeps
    write_bit_stream(buff, &bitPos, 8, 23);                            // version
    write_bit_stream(buff, &bitPos, 8, 1);                             // type = performance

    write_perf_header(buff, &bitPos);
    protocol_include_engine_only(engineOnly);

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        uint32_t savedU1 = gPatchDescr[slot].unknown1;
        uint32_t savedU2 = gPatchDescr[slot].unknown2;
        gPatchDescr[slot].unknown1 = 0;
        gPatchDescr[slot].unknown2 = 0;
        write_patch_descr(slot, buff, &bitPos);
        gPatchDescr[slot].unknown1 = savedU1;
        gPatchDescr[slot].unknown2 = savedU2;
        write_module_list(slot, locationVa, buff, &bitPos);
        write_module_list(slot, locationFx, buff, &bitPos);
        write_current_note_2_perf(slot, buff, &bitPos);
        write_cable_list(slot, locationVa, buff, &bitPos);
        write_cable_list(slot, locationFx, buff, &bitPos);
        write_param_list(slot, locationMorph, buff, &bitPos, NUM_VARIATIONS);
        write_param_list(slot, locationVa, buff, &bitPos, NUM_VARIATIONS);
        write_param_list(slot, locationFx, buff, &bitPos, NUM_VARIATIONS);
        write_morph_params(slot, buff, &bitPos, NUM_VARIATIONS);
        write_knobs(slot, buff, &bitPos);
        write_controllers(slot, buff, &bitPos);
        write_param_names(slot, locationMorph, buff, &bitPos);   // protocol.c notes §27
        write_param_names(slot, locationVa, buff, &bitPos);
        write_param_names(slot, locationFx, buff, &bitPos);
        write_module_names(slot, locationVa, buff, &bitPos);
        write_module_names(slot, locationFx, buff, &bitPos);
        write_patch_notes(slot, buff, &bitPos);   // protocol.c notes §29 - the slot's notes, as the G2 writes them
    }

    protocol_include_engine_only(false);
    write_global_knobs(buff, &bitPos);

    bitPos  = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(bitPos));
    calcCrc = calc_crc16(buff, BIT_TO_BYTE_ROUND_UP(bitPos));
    write_bit_stream(buff, &bitPos, 16, calcCrc);

    size_t    binLen = BIT_TO_BYTE_ROUND_UP(bitPos);

    if (binLen > ((PERF_FILE_SIZE * 3) / 4)) {
        LOG_ERROR("Write file size > 3/4 of %d, might need to increase PERF_FILE_SIZE\n", PERF_FILE_SIZE);
    }
    uint8_t * image  = (uint8_t *)malloc(headLen + binLen);

    if (image != NULL) {
        memcpy(image, header, headLen);
        memcpy(image + headLen, buff, binLen);

        if (sizeOut != NULL) {
            *sizeOut = headLen + binLen;
        }
    }
    free(buff);
    free(header);
    return image;
}

int write_perf_to_file(const char * filepath) {
    size_t    size  = 0;
    uint8_t * image = write_perf_to_memory(&size, has_suffix(filepath, PRFX_EXTENSION));   // notes §3

    return write_image_to_file(filepath, image, size);
}
