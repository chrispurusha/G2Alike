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
// Notes: Docs/code-notes/protocol.c.md - "// notes §k" refers there.

// notes §1

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <time.h>   // timestamping the param-count mismatch record — see record_param_count_mismatch()

#include "defs.h"
#include "synthlibDefs.h"
#include "types.h"
#include "utils.h"
#include "dataBase.h"
#include "moduleResourcesAccess.h"
#include "msgQueue.h"
#include "globalVars.h"
#include "undo.h"   // undo_push_param_change() — the linked-variation fan-out records one entry per variation

// notes §2
static void record_param_count_mismatch(tModuleType moduleType, uint32_t deviceCount, uint32_t tableCount) {
    static bool  reported[moduleTypeMax] = {0};

    if ((moduleType >= moduleTypeMax) || (reported[moduleType] == true)) {
        return;
    }
    reported[moduleType] = true;

    char         path[1024]              = {0};
    const char * home                    = getenv("HOME");

    snprintf(path, sizeof(path), "%s/G2_param_count_mismatch.log", (home != NULL) ? home : "/tmp");

    FILE *       file                    = fopen(path, "a");

    if (file == NULL) {
        return;
    }
    time_t       now                     = time(NULL);
    struct tm    tmInfo;

    localtime_r(&now, &tmInfo);
    fprintf(file, "%04d-%02d-%02d %02d:%02d:%02d  module type %u (%s): G2 says %u parameters, paramLocationList has %u%s\n",
            tmInfo.tm_year + 1900, tmInfo.tm_mon + 1, tmInfo.tm_mday,
            tmInfo.tm_hour, tmInfo.tm_min, tmInfo.tm_sec,
            (unsigned)moduleType, gModuleProperties[moduleType].name,
            deviceCount, tableCount,
            (deviceCount > tableCount) ? "  <-- ROWS MISSING FROM OUR TABLE" : "");
    fclose(file);
}

// notes §32 - where the data being parsed ends, on this thread; NULL for no limit
static _Thread_local const uint8_t * sReadEnd = NULL;

const uint8_t * protocol_read_limit(const uint8_t * end) {
    const uint8_t * previous = sReadEnd;

    sReadEnd = end;
    return previous;
}

static bool read_past_end(const uint8_t * buff, uint32_t bitPos, uint32_t numBits) {
    return (sReadEnd != NULL) && ((buff + (((uint64_t)bitPos + numBits + 7u) >> 3)) > sReadEnd);
}

// read_bit_stream(), but zero past the end of the data
uint32_t read_bits(uint8_t * buff, uint32_t * bitPos, uint32_t numBits) {
    if (read_past_end(buff, *bitPos, numBits)) {
        *bitPos += numBits;
        return 0;
    }
    return read_bit_stream(buff, bitPos, numBits);
}

void read_clavia_string(uint8_t * buff, uint32_t * bitPos, char * name, int nameSize) {
    int i = 0;

    if (nameSize != CLAVIA_NAME_SIZE + 1) {
        LOG_ERROR("Called with invalid size of %d\n", nameSize);
        return;
    }
    pthread_mutex_lock(&gStringCopyMutex);

    memset(name, 0, nameSize);

    for (i = 0; i < CLAVIA_NAME_SIZE; i++) {
        name[i] = (uint8_t)read_bits(buff, bitPos, 8);

        if (name[i] == '\0') {
            break;
        }
    }

    pthread_mutex_unlock(&gStringCopyMutex);
}

void write_clavia_string(uint8_t * buff, uint32_t * bitPos, const char * name) {
    int i = 0;

    pthread_mutex_lock(&gStringCopyMutex);

    for (i = 0; i < CLAVIA_NAME_SIZE; i++) {
        write_bit_stream(buff, bitPos, 8, (uint8_t)name[i]);

        if (name[i] == '\0') {
            break;
        }
    }

    pthread_mutex_unlock(&gStringCopyMutex);
}

void parse_patch_descr(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    gPatchDescr[slot].unknown1        = read_bits(buff, subOffset, 32);
    gPatchDescr[slot].unknown2        = read_bits(buff, subOffset, 29);
    gPatchDescr[slot].voiceCount      = read_bits(buff, subOffset, 5);
    gPatchDescr[slot].barPosition     = read_bits(buff, subOffset, 14);
    gPatchDescr[slot].unknown3        = read_bits(buff, subOffset, 3);
    gPatchDescr[slot].visible[0]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].visible[1]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].visible[2]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].visible[3]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].visible[4]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].visible[5]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].visible[6]      = read_bits(buff, subOffset, 1);
    gPatchDescr[slot].monoPoly        = read_bits(buff, subOffset, 2);
    uint32_t variation = read_bits(buff, subOffset, 8);

    gPatchDescr[slot].activeVariation = (variation < NUM_VARIATIONS_USB) ? variation : 0u;
    gPatchDescr[slot].category        = read_bits(buff, subOffset, 8);
    gPatchDescr[slot].unknown4        = read_bits(buff, subOffset, 12);

    LOG_MODULE_DATA("  Voice Count %u\n", gPatchDescr[slot].voiceCount);
    LOG_MODULE_DATA("  Bar Position %u\n", gPatchDescr[slot].barPosition);
    LOG_MODULE_DATA("  Red %u\n", gPatchDescr[slot].visible[0]);
    LOG_MODULE_DATA("  Blue %u\n", gPatchDescr[slot].visible[1]);
    LOG_MODULE_DATA("  Yellow %u\n", gPatchDescr[slot].visible[2]);
    LOG_MODULE_DATA("  Orange %u\n", gPatchDescr[slot].visible[3]);
    LOG_MODULE_DATA("  Green %u\n", gPatchDescr[slot].visible[4]);
    LOG_MODULE_DATA("  Purple %u\n", gPatchDescr[slot].visible[5]);
    LOG_MODULE_DATA("  White %u\n", gPatchDescr[slot].visible[6]);
    LOG_MODULE_DATA("  Mono Poly %u\n", gPatchDescr[slot].monoPoly);
    LOG_MODULE_DATA("  Active Variation %u\n", gPatchDescr[slot].activeVariation);
    LOG_MODULE_DATA("  Category %u\n", gPatchDescr[slot].category);

    if (slot == gSlot) {
        set_exclusive_button_highlight(topbarVariation1Id, topbarVariationInitId, (tTopbarControlId)(topbarVariation1Id + gPatchDescr[slot].activeVariation));
    }
}

// notes §3
uint8_t peek_patch_category(const uint8_t * content, uint32_t contentLen) {
    uint32_t bitOffset = 0;

    while (BIT_TO_BYTE(bitOffset) < contentLen) {
        uint8_t type  = (uint8_t)read_bits((uint8_t *)content, &bitOffset, 8);
        int16_t count = 0;

        if (type != SUB_RESPONSE_SEL_PARAM_PAGE) {
            // Two more bytes than the loop guard checked for — see parse_patch().
            if ((BIT_TO_BYTE(bitOffset) + 2) > contentLen) {
                break;
            }
            count = (int16_t)read_bits((uint8_t *)content, &bitOffset, 16);

            if ((count < 0) || (BIT_TO_BYTE(bitOffset) + (uint32_t)count > contentLen)) {
                break;
            }
        }

        if (type == SUB_RESPONSE_PATCH_DESCRIPTION) {
            // category sits 100 bits into patch_descr's payload: unknown1(32) + unknown2(29) +
            // voiceCount(5) + barPosition(14) + unknown3(3) + visible[0..6](7*1) + monoPoly(2) +
            // activeVariation(8) — see parse_patch_descr above.
            uint32_t categoryBitOffset = bitOffset + 100;

            return (uint8_t)read_bits((uint8_t *)content, &categoryBitOffset, 8);
        }
        bitOffset += SIGNED_BYTE_TO_BIT(count);
    }
    return 0;
}

void write_patch_descr(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_PATCH_DESCRIPTION);
    write_bit_stream(buff, bitPos, 16, 15); // Length of following in bytes
    write_bit_stream(buff, bitPos, 32, gPatchDescr[slot].unknown1);
    write_bit_stream(buff, bitPos, 29, gPatchDescr[slot].unknown2);
    write_bit_stream(buff, bitPos, 5, gPatchDescr[slot].voiceCount);
    write_bit_stream(buff, bitPos, 14, gPatchDescr[slot].barPosition);
    write_bit_stream(buff, bitPos, 3, gPatchDescr[slot].unknown3);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[0]);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[1]);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[2]);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[3]);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[4]);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[5]);
    write_bit_stream(buff, bitPos, 1, gPatchDescr[slot].visible[6]);
    write_bit_stream(buff, bitPos, 2, gPatchDescr[slot].monoPoly);
    // notes §31
    write_bit_stream(buff, bitPos, 8, (gPatchDescr[slot].activeVariation < NUM_VARIATIONS) ? gPatchDescr[slot].activeVariation : gPatchDescr[slot].plainVariation);
    write_bit_stream(buff, bitPos, 8, gPatchDescr[slot].category);
    write_bit_stream(buff, bitPos, 12, gPatchDescr[slot].unknown4);

    *bitPos = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));
}

void parse_module_list(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    uint32_t   i           = 0;
    uint32_t   j           = 0;
    uint32_t   type        = 0;
    tModuleKey key         = {0};
    tModule *  module      = NULL;

    LOG_MODULE_DATA("Module list\n");

    key.slot     = slot;
    key.location = read_bits(buff, subOffset, 2);
    LOG_MODULE_DATA("Location       0x%x\n", key.location);
    uint32_t   moduleCount = read_bits(buff, subOffset, 8);
    LOG_MODULE_DATA("Module Count   %d\n", moduleCount);

    for (i = 0; (i < moduleCount) && !read_past_end(buff, *subOffset, 1); i++) {
        type                        = read_bits(buff, subOffset, 8);
        key.index                   = read_bits(buff, subOffset, 8);

        if ((key.location >= (uint32_t)locationMax) || (key.index >= MAX_NUM_MODULES)) {
            LOG_ERROR("Module key out of bounds location=%u index=%u\n", key.location, key.index);
            break;
        }

        if (type >= (uint32_t)moduleTypeMax) {
            LOG_ERROR("Module type %u unknown, index=%u\n", type, key.index);
            type = (uint32_t)moduleTypeUnknown0;
        }
        module                      = get_module_slot(key.slot, key.location, key.index);
        module->active              = true;
        module->key                 = key;
        module->type                = type;
        module->column              = read_bits(buff, subOffset, 7);
        module->row                 = read_bits(buff, subOffset, 7);
        module->colour              = read_bits(buff, subOffset, 8);
        module->upRate              = read_bits(buff, subOffset, 1);
        module->excludeFromMutation = read_bits(buff, subOffset, 1);
        module->unknown1            = read_bits(buff, subOffset, 6);
        module->modeCount           = read_bits(buff, subOffset, 4);

        // notes §4
        if (module->modeCount > MAX_NUM_MODES) {
            LOG_ERROR("Module type %u reports %u modes, MAX_NUM_MODES is %u — storing the first %u\n",
                      module->type, module->modeCount, MAX_NUM_MODES, MAX_NUM_MODES);
            EXIT_IN_DEBUG();
        }
        // The connector array is static per module type, and the sound engine's cable lookups read
        // it. Fill it here rather than leaving it to the renderer, so a patch parsed with no GUI
        // present still resolves its modulation inputs.
        populate_module_connectors(module);

        LOG_MODULE_DATA("Module type %u\n", module->type);
        LOG_MODULE_DATA("Module column %u\n", module->column);
        LOG_MODULE_DATA("Module row %u\n", module->row);
        LOG_MODULE_DATA("Module index=%u type=%u excludeFromMutation=%u unknown1=%u\n",
                        key.index, type, module->excludeFromMutation, module->unknown1);

        for (j = 0; j < module->modeCount; j++) {
            uint32_t modeValue = read_bits(buff, subOffset, 6);

            if (j < MAX_NUM_MODES) {
                module->mode[j].value = modeValue;
            }
            LOG_MODULE_DATA("Mode index %u = %u\n", j, modeValue);
        }

        // notes §25 - a file older than a mode carries fewer than its type has: the rest at their defaults,
        // so the module is whole when it is played or sent to the instrument
        uint32_t typeModes = module_mode_count(type);

        if ((module->modeCount < typeModes) && (typeModes <= MAX_NUM_MODES)) {
            for (j = module->modeCount; j < typeModes; j++) {
                module->mode[j].value = module_mode_default(type, j);
            }

            module->modeCount = typeModes;
        }
        LOG_MODULE_DATA("Number connectors for module %u\n", module_connector_count(type));
    }
}

// dataBase.c notes §8 - an engine-only module, and anything naming it, is left out of every patch written,
// except a .pchx (patchWrite.c notes §2), which this thread asks for while it writes one
static _Thread_local bool sIncludeEngineOnly;

void protocol_include_engine_only(bool include) {
    sIncludeEngineOnly = include;
}

static bool kept_off_device(uint32_t slot, uint32_t location, uint32_t index) {
    if (sIncludeEngineOnly || (location >= (uint32_t)locationMorph) || (index >= MAX_NUM_MODULES)) {
        return false;
    }
    tModule * module = get_module_slot(slot, location, index);

    return (module != NULL) && module->active && module_is_engine_only(module->type);
}

void write_module_list(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos) {
    uint32_t moduleCount       = 0;
    uint32_t sizeBitPos        = 0;
    uint32_t moduleCountBitPos = 0;
    uint32_t j                 = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_MODULE_LIST);

    sizeBitPos        = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    write_bit_stream(buff, bitPos, 2, location);

    moduleCountBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 8, 0);   // Populated later

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(slot, location, i);

        if (!module->active || kept_off_device(slot, location, i)) {
            continue;
        }
        moduleCount++;
        write_bit_stream(buff, bitPos, 8, module->type);
        write_bit_stream(buff, bitPos, 8, module->key.index);
        write_bit_stream(buff, bitPos, 7, module->column);
        write_bit_stream(buff, bitPos, 7, module->row);
        write_bit_stream(buff, bitPos, 8, module->colour);
        write_bit_stream(buff, bitPos, 1, module->upRate);
        write_bit_stream(buff, bitPos, 1, module->excludeFromMutation);
        write_bit_stream(buff, bitPos, 6, module->unknown1);
        write_bit_stream(buff, bitPos, 4, module->modeCount);

        // notes §5
        for (j = 0; j < module->modeCount; j++) {
            write_bit_stream(buff, bitPos, 6, (j < MAX_NUM_MODES) ? module->mode[j].value : 0);
        }
    }

    *bitPos = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
    write_bit_stream(buff, &moduleCountBitPos, 8, moduleCount);
}

void parse_cable_list(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    tCableKey key        = {0};
    tCable    cable      = {0};

    LOG_MODULE_DATA("Cable list\n");

    key.slot     = slot;
    key.location = read_bits(buff, subOffset, 2);
    LOG_MODULE_DATA("Location       0x%x\n", key.location);
    read_bits(buff, subOffset, 6);                         // byte-align before GetUWord
    uint32_t  cableCount = read_bits(buff, subOffset, 16); // high byte then low byte
    LOG_MODULE_DATA("Cable Count    %d\n", cableCount);

    for (uint32_t i = 0; (i < cableCount) && !read_past_end(buff, *subOffset, 32); i++) {
        cable.colour             = read_bits(buff, subOffset, 3);
        key.moduleFromIndex      = read_bits(buff, subOffset, 8); // key will get written into struct on write
        key.connectorFromIoCount = read_bits(buff, subOffset, 6);
        key.linkType             = read_bits(buff, subOffset, 1); // 1 = output to input, 0 = input to input
        key.moduleToIndex        = read_bits(buff, subOffset, 8);
        key.connectorToIoCount   = read_bits(buff, subOffset, 6);

        write_cable(key, &cable);
    }
}

void write_cable_list(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos) {
    uint32_t cableCount       = 0;
    uint32_t sizeBitPos       = 0;
    uint32_t cableCountBitPos = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_CABLE_LIST);

    sizeBitPos       = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later
    write_bit_stream(buff, bitPos, 2, location);
    write_bit_stream(buff, bitPos, 6, 0);   // byte-align before PutUWord

    cableCountBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    cableCount       = 0;

    for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
        tCable * cable = get_cable_slot(slot, (uint32_t)location, i);

        if (  (cable == NULL) || !cable->active
           || kept_off_device(slot, location, cable->key.moduleFromIndex) || kept_off_device(slot, location, cable->key.moduleToIndex)) {
            continue;
        }
        cableCount++;
        write_bit_stream(buff, bitPos, 3, cable->colour);
        write_bit_stream(buff, bitPos, 8, cable->key.moduleFromIndex);
        write_bit_stream(buff, bitPos, 6, cable->key.connectorFromIoCount);
        write_bit_stream(buff, bitPos, 1, cable->key.linkType);
        write_bit_stream(buff, bitPos, 8, cable->key.moduleToIndex);
        write_bit_stream(buff, bitPos, 6, cable->key.connectorToIoCount);
    }

    *bitPos          = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);

    write_bit_stream(buff, &cableCountBitPos, 16, cableCount);
}

// notes §28 - the variations the slot's last parsed patch held (8 before format 15 or so); parse and upgrade
// run on one thread
static _Thread_local uint32_t sParsedVariations[MAX_SLOTS] = {0};

void parse_param_list(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    uint32_t   numVariations = 0;
    uint32_t   paramCount    = 0;
    uint32_t   moduleCount   = 0;
    uint32_t   paramValue    = 0;
    tModuleKey key           = {0};
    int        i             = 0;
    int        j             = 0;
    int        k             = 0;

    LOG_MODULE_DATA("Param list\n");
    key.slot      = slot;
    key.location  = read_bits(buff, subOffset, 2);
    LOG_MODULE_DATA("Location       0x%x\n", key.location);     // 0..1 = param list, 2 = patch settings!?
    // SWITCH ON LOC BEING 0..1 or 2 2 = line 4112 in file.pas
    moduleCount   = read_bits(buff, subOffset, 8);
    LOG_MODULE_DATA("Module Count      %u\n", moduleCount);
    numVariations = read_bits(buff, subOffset, 8);
    LOG_MODULE_DATA("Variation Count      %u\n", numVariations);

    if ((slot < MAX_SLOTS) && (moduleCount > 0)) {
        sParsedVariations[slot] = numVariations;
    }

    // notes §6
    if ((moduleCount > 0) && (numVariations != 9) && (numVariations != 10)) {
        LOG_ERROR("parse_param_list: unexpected Variation Count %u (expected 9 or 10)\n", numVariations);
    }

    if (numVariations > 10) {
        LOG_MODULE_DATA("Variation Count > 10\n");
        return;
    }

    for (i = 0; (i < moduleCount) && !read_past_end(buff, *subOffset, 1); i++) {
        key.index                = read_bits(buff, subOffset, 8);

        paramCount               = read_bits(buff, subOffset, 7);
        LOG_MODULE_DATA("  variation list param count = %u\n", paramCount);

        if (paramCount >= MAX_NUM_PARAMETERS) {
            LOG_ERROR("MAX_NUM_PARAMETERS needs increasing to >= %u\n", paramCount + 1);
            break;
        }

        if ((key.location >= (uint32_t)locationMax) || (key.index >= MAX_NUM_MODULES)) {
            LOG_ERROR("parse_param_list: key out of bounds location=%u index=%u\n", key.location, key.index);
            break;
        }
        tModule * module = get_module_slot(key.slot, key.location, key.index);
        module->key              = key;
        module->active           = true;
        module->actualParamCount = paramCount;

        // notes §7
        if ((module->type != moduleTypeUnknown0) && (module_device_param_count(module->type) > 0)) {
            if (paramCount != module_device_param_count(module->type)) {
                LOG_ERROR("Incorrect number of parameters on module %u %s count from G2 = %u, our structures = %u\n", module->type, gModuleProperties[module->type].name, paramCount, module_device_param_count(module->type));
                record_param_count_mismatch(module->type, paramCount, module_device_param_count(module->type));
            }
        }

        for (j = 0; j < numVariations; j++) {
            uint32_t variation = read_bits(buff, subOffset, 8);

            if (variation == 0) {
                LOG_MODULE_DATA("  Variation %u\n", variation);
            }

            if (j != variation) {
                LOG_WARNING("loop var %u != variation %u\n", j, variation);
            }

            for (k = 0; k < paramCount; k++) {
                paramValue = read_bits(buff, subOffset, 7);

                if (variation == 0) {
                    LOG_MODULE_DATA("   Param number %02d param value %02d\n", k, paramValue);
                }

                if (variation == 9) {
                    if (module->param[8][k].value != paramValue) {
                        LOG_MODULE_DATA("   Difference on init value in 8 = %02d 9 = %02d\n", module->param[8][k].value, paramValue);
                    }
                }
                set_param_value(module, j, k, paramValue);
            }
        }

        // notes §24 - a file from before an engine-only module gained a parameter: the new ones start at
        // their defaults, and the module carries its full count from here, so the next save writes them
        if (module_is_engine_only(module->type) && (paramCount < module_param_count(module->type))) {
            uint32_t full = module_param_count(module->type);

            for (j = 0; j < NUM_VARIATIONS; j++) {
                for (k = paramCount; (k < full) && (k < MAX_NUM_PARAMETERS); k++) {
                    set_param_value(module, j, k, module_param_default(module->type, k));
                }
            }

            module->actualParamCount = full;
        }
    }
}

// Variations first .. first + numVariations - 1; a patch writes from 0, the Mutator's audition 9 alone
static void write_param_list_from(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos, uint32_t first, uint32_t numVariations);

void write_param_list(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos, uint32_t numVariations) {
    write_param_list_from(slot, location, buff, bitPos, 0, numVariations);
}

void write_param_list_variation(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos, uint32_t variation) {
    write_param_list_from(slot, location, buff, bitPos, variation, 1);
}

static void write_param_list_from(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos, uint32_t first, uint32_t numVariations) {
    uint32_t moduleCount       = 0;
    uint32_t sizeBitPos        = 0;
    uint32_t moduleCountBitPos = 0;
    uint32_t variationsBitPos  = 0;
    uint32_t paramCount        = 0;
    // notes §8
    uint32_t variations        = numVariations;
    uint32_t i                 = 0;
    uint32_t j                 = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_PARAM_LIST);

    sizeBitPos        = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    write_bit_stream(buff, bitPos, 2, location);

    moduleCountBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 8, 0);   // Populated later

    variationsBitPos  = *bitPos;
    write_bit_stream(buff, bitPos, 8, 0);   // Write 9 for files, not 10!

    for (i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(slot, location, i);

        if (!module->active || kept_off_device(slot, location, i)) {
            continue;
        }
        paramCount = module->actualParamCount;

        // notes §9
        if ((paramCount == 0) && (location == locationMorph)) {
            paramCount = patch_setting_param_count(i);
        } else if (paramCount == 0) {
            paramCount = module_param_count(module->type);
        }

        if (paramCount > 0) {
            moduleCount++;

            write_bit_stream(buff, bitPos, 8, module->key.index);
            write_bit_stream(buff, bitPos, 7, paramCount);

            for (uint32_t v = first; v < (first + numVariations); v++) {
                write_bit_stream(buff, bitPos, 8, v);

                for (j = 0; j < paramCount; j++) {
                    uint32_t value = module->param[v][j].value;

                    // moduleResourcesAccess.c notes §7 - an engine-only output reaches the G2 as Out 1/2
                    write_bit_stream(buff, bitPos, 7, sIncludeEngineOnly ? value : param_value_for_g2(module->type, j, value));
                }
            }
        }
    }

    *bitPos = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &variationsBitPos, 8, variations);
    write_bit_stream(buff, &moduleCountBitPos, 8, moduleCount);
    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void parse_morph_params(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    tModuleKey key             = {0};
    uint32_t   numVariations   = 0;
    uint32_t   morphCount      = 0;
    uint32_t   variation       = 0;
    uint32_t   morphParamCount = 0;
    uint32_t   paramIndex      = 0;
    uint32_t   morph           = 0;
    uint32_t   range           = 0;
    int        j               = 0;
    int        k               = 0;

    numVariations     = read_bits(buff, subOffset, 8);
    morphCount        = read_bits(buff, subOffset, 4);
    gMorphCount[slot] = (morphCount < NUM_MORPHS) ? morphCount : NUM_MORPHS;

    for (j = 0; j < (int)morphCount; j++) {
        read_bits(buff, subOffset, 2);  // keyboard morph assign (discard)
    }

    LOG_MODULE_DATA("Variations %u Morph Count %u\n", numVariations, gMorphCount[slot]);

    for (j = 0; (j < numVariations) && !read_past_end(buff, *subOffset, 1); j++) {
        variation       = read_bits(buff, subOffset, 8);

        for (k = 0; k < (int)morphCount; k++) {
            read_bits(buff, subOffset, 7);  // morph value per morph (discard)
        }

        morphParamCount = read_bits(buff, subOffset, 8);
        LOG_MODULE_DATA("Variation %u Morph param count %u\n", variation, morphParamCount);

        for (k = 0; k < morphParamCount; k++) {
            key.slot     = slot;
            key.location = read_bits(buff, subOffset, 2);
            key.index    = read_bits(buff, subOffset, 8);
            paramIndex   = read_bits(buff, subOffset, 7);
            morph        = read_bits(buff, subOffset, 4);
            range        = read_bits(buff, subOffset, 8);

            LOG_MODULE_DATA("  Location %u\n", key.location);
            LOG_MODULE_DATA("  Module index %u\n", key.index);
            LOG_MODULE_DATA("  Param index %u\n", paramIndex);
            LOG_MODULE_DATA("  Morph %u\n", morph);
            LOG_MODULE_DATA("  Range %u\n", range);

            if ((key.location < (uint32_t)locationMax) && (key.index < MAX_NUM_MODULES)) {
                tModule * module = get_module_slot(key.slot, key.location, key.index);

                if ((morph < NUM_MORPHS) && (variation < NUM_VARIATIONS_USB) && (paramIndex < MAX_NUM_PARAMETERS)) {
                    module->param[variation][paramIndex].morphRange[morph] = (uint8_t)range;
                } else {
                    LOG_ERROR("morph index %u, variation %u or parameter %u out of range\n", morph, variation, paramIndex);
                }
            }
        }
    }
}

static void write_morph_params_from(uint32_t slot, uint8_t * buff, uint32_t * bitPos, uint32_t first, uint32_t numVariations);

void write_morph_params(uint32_t slot, uint8_t * buff, uint32_t * bitPos, uint32_t numVariations) {
    write_morph_params_from(slot, buff, bitPos, 0, numVariations);
}

void write_morph_params_variation(uint32_t slot, uint8_t * buff, uint32_t * bitPos, uint32_t variation) {
    write_morph_params_from(slot, buff, bitPos, variation, 1);
}

static void write_morph_params_from(uint32_t slot, uint8_t * buff, uint32_t * bitPos, uint32_t first, uint32_t numVariations) {
    uint32_t sizeBitPos            = 0;
    uint32_t morphParamCountBitPos = 0;
    uint32_t morphParamCount       = 0;
    uint32_t paramCount            = 0;
    uint32_t i                     = 0;
    uint32_t j                     = 0;
    uint32_t m                     = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_MORPH_PARAMS);

    sizeBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);            // Populated later

    write_bit_stream(buff, bitPos, 8, numVariations); // Variation count (9)
    write_bit_stream(buff, bitPos, 4, gMorphCount[slot]);

    for (m = 0; m < gMorphCount[slot]; m++) {
        write_bit_stream(buff, bitPos, 2, 0);  // keyboard morph assign (zero)
    }

    for (i = first; i < (first + numVariations); i++) {
        write_bit_stream(buff, bitPos, 8, i);  // Variation number

        for (m = 0; m < gMorphCount[slot]; m++) {
            write_bit_stream(buff, bitPos, 7, 0);  // morph value (zero)
        }

        morphParamCountBitPos = *bitPos;
        write_bit_stream(buff, bitPos, 8, 0);  // Populated later

        morphParamCount       = 0;

        for (uint32_t l = 0; l < (uint32_t)locationMax; l++) {
            for (uint32_t idx = 0; idx < MAX_NUM_MODULES; idx++) {
                tModule * module = get_module_slot(slot, l, idx);

                if (!module->active || kept_off_device(slot, l, idx)) {
                    continue;
                }
                paramCount = module->actualParamCount;

                for (j = 0; j < paramCount; j++) {
                    for (m = 0; m < gMorphCount[slot]; m++) {
                        if (module->param[i][j].morphRange[m] != 0) {
                            morphParamCount++;
                            write_bit_stream(buff, bitPos, 2, module->key.location);
                            write_bit_stream(buff, bitPos, 8, module->key.index);
                            write_bit_stream(buff, bitPos, 7, j);
                            write_bit_stream(buff, bitPos, 4, m);
                            write_bit_stream(buff, bitPos, 8, module->param[i][j].morphRange[m]);
                        }
                    }
                }
            }
        }

        write_bit_stream(buff, &morphParamCountBitPos, 8, morphParamCount);
    }

    *bitPos = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

static void parse_knob_common_fields(uint8_t * buff, uint32_t * bitPos, tKnob * knob) {
    knob->assigned = read_bits(buff, bitPos, 1);

    if (knob->assigned) {
        knob->location    = read_bits(buff, bitPos, 2);
        knob->moduleIndex = read_bits(buff, bitPos, 8);
        knob->isLed       = read_bits(buff, bitPos, 2);
        knob->paramIndex  = read_bits(buff, bitPos, 7);
    }
}

void parse_knobs(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    uint32_t knobCount = 0;
    int      i         = 0;

    if (slot >= MAX_SLOTS) {
        return;
    }
    knobCount = read_bits(buff, subOffset, 16);
    LOG_MODULE_DATA("  Knob Count %u\n", knobCount);

    // The G2 always sends exactly KNOB_COUNT (120) entries; guard against
    // malformed data sending more than we have storage for.
    if (knobCount > MAX_NUM_KNOBS) {
        LOG_ERROR("parse_knobs: knobCount %u exceeds KNOB_COUNT %u\n", knobCount, MAX_NUM_KNOBS);
        knobCount = MAX_NUM_KNOBS;
    }
    // Clear the list before repopulating
    memset(&gKnobArray[slot], 0, sizeof(tKnobArray));

    for (i = 0; i < (int)knobCount; i++) {
        tKnob * knob = &gKnobArray[slot].knob[i];

        parse_knob_common_fields(buff, subOffset, knob);

        if (knob->assigned) {
            LOG_MODULE_DATA("  Knob %d: location %u module %u isLed %u param %u\n",
                            i, knob->location, knob->moduleIndex, knob->isLed, knob->paramIndex);
        }
    }
}

void parse_global_knobs(uint8_t * buff, uint32_t * bitPos) {
    uint32_t knobCount = read_bits(buff, bitPos, 16);

    LOG_MODULE_DATA("  Global knob count %u\n", knobCount);

    if (knobCount > MAX_NUM_KNOBS) {
        LOG_ERROR("parse_global_knobs: count %u exceeds %u\n", knobCount, MAX_NUM_KNOBS);
        knobCount = MAX_NUM_KNOBS;
    }
    memset(gGlobalKnobArray, 0, sizeof(gGlobalKnobArray));

    for (uint32_t i = 0; i < knobCount; i++) {
        tKnob         knob  = {0};
        tGlobalKnob * gKnob = &gGlobalKnobArray[i];

        parse_knob_common_fields(buff, bitPos, &knob);
        gKnob->assigned    = knob.assigned;
        gKnob->location    = knob.location;
        gKnob->moduleIndex = knob.moduleIndex;
        gKnob->isLed       = knob.isLed;
        gKnob->paramIndex  = knob.paramIndex;

        if (gKnob->assigned) {
            gKnob->slotIndex = read_bits(buff, bitPos, 2);
            LOG_MODULE_DATA("  Global knob %u: slot %u location %u module %u isLed %u param %u\n",
                            i, gKnob->slotIndex, gKnob->location, gKnob->moduleIndex, gKnob->isLed, gKnob->paramIndex);
        }
    }
}

void write_knobs(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    int      i          = 0;
    uint32_t sizeBitPos = 0;

    if (slot >= MAX_SLOTS) {
        return;
    }
    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_KNOBS);

    sizeBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    write_bit_stream(buff, bitPos, 16, MAX_NUM_KNOBS);

    for (i = 0; i < MAX_NUM_KNOBS; i++) {
        bool assigned = gKnobArray[slot].knob[i].assigned
                        && !kept_off_device(slot, gKnobArray[slot].knob[i].location, gKnobArray[slot].knob[i].moduleIndex);

        write_bit_stream(buff, bitPos, 1, assigned ? 1 : 0);

        if (assigned) {
            write_bit_stream(buff, bitPos, 2, gKnobArray[slot].knob[i].location);
            write_bit_stream(buff, bitPos, 8, gKnobArray[slot].knob[i].moduleIndex);
            write_bit_stream(buff, bitPos, 2, gKnobArray[slot].knob[i].isLed);
            write_bit_stream(buff, bitPos, 7, gKnobArray[slot].knob[i].paramIndex);
        }
    }

    *bitPos    = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void parse_controllers(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    tModuleKey key             = {0};
    uint32_t   controllerCount = 0;
    uint32_t   paramIndex      = 0;
    int        i               = 0;

    LOG_MODULE_DATA("Controllers\n");

    controllerCount = read_bits(buff, subOffset, 7);
    LOG_MODULE_DATA("  Controller Count %u\n", controllerCount);

    if (controllerCount > MAX_NUM_CONTROLLERS) {
        LOG_ERROR("Controller count %u exceeds MAX_NUM_CONTROLLERS %u\n", controllerCount, MAX_NUM_CONTROLLERS);
        controllerCount = MAX_NUM_CONTROLLERS;
    }

    for (i = 0; i < controllerCount; i++) {
        gControllerArray[slot].controller[i].midiCC      = read_bits(buff, subOffset, 7);
        key.slot                                         = slot;
        key.location                                     = read_bits(buff, subOffset, 2);
        key.index                                        = read_bits(buff, subOffset, 8);
        paramIndex                                       = read_bits(buff, subOffset, 7);
        gControllerArray[slot].controller[i].location    = key.location;
        gControllerArray[slot].controller[i].moduleIndex = key.index;
        gControllerArray[slot].controller[i].paramIndex  = paramIndex;

        LOG_MODULE_DATA("  Controller %d: MidiCC %u Location %u ModuleIndex %u ParamIndex %u\n",
                        i, gControllerArray[slot].controller[i].midiCC, key.location, key.index, paramIndex);

        // Shadow onto the module param for convenient per-param lookup
        tModule * module = get_module(key);

        if (module != NULL) {
            if (paramIndex < MAX_NUM_PARAMETERS) {
                module->param[0][paramIndex].midiCC    = gControllerArray[slot].controller[i].midiCC;
                module->param[0][paramIndex].hasMidiCC = true;
            } else {
                LOG_ERROR("Controller paramIndex %u out of range for module %u\n", paramIndex, key.index);
            }
        }
    }

    gControllerCount[slot] = controllerCount;
}

void write_controllers(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    uint32_t sizeBitPos            = 0;
    uint32_t controllerCountBitPos = 0;
    uint32_t i                     = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_CONTROLLERS);

    sizeBitPos            = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    controllerCountBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 7, 0);   // Populated later

    uint32_t written               = 0;

    for (i = 0; i < gControllerCount[slot]; i++) {
        if (kept_off_device(slot, gControllerArray[slot].controller[i].location, gControllerArray[slot].controller[i].moduleIndex)) {
            continue;
        }
        written++;
        write_bit_stream(buff, bitPos, 7, gControllerArray[slot].controller[i].midiCC);
        write_bit_stream(buff, bitPos, 2, gControllerArray[slot].controller[i].location);
        write_bit_stream(buff, bitPos, 8, gControllerArray[slot].controller[i].moduleIndex);
        write_bit_stream(buff, bitPos, 7, gControllerArray[slot].controller[i].paramIndex);
    }

    *bitPos               = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &controllerCountBitPos, 7, written);
    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void parse_param_names(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    uint32_t   nameCount    = 0;
    uint32_t   paramLength  = 0;
    uint32_t   moduleLength = 0;
    tModuleKey key          = {0};
    int        i            = 0;
    int        j            = 0;
    int        labelIndex   = 0;
    int        k            = 0;
    uint32_t   isString     = 0;
    uint32_t   paramIndex   = 0;
    uint32_t   numLabels    = 0;

    LOG_MODULE_DATA("Param names\n");

    key.slot     = slot;
    key.location = read_bits(buff, subOffset, 2);
    LOG_MODULE_DATA("Location       0x%x\n", key.location);
    nameCount    = read_bits(buff, subOffset, 8);
    LOG_MODULE_DATA("NameCount      %d\n", nameCount);

    for (i = 0; i < nameCount; i++) {
        key.index    = read_bits(buff, subOffset, 8);
        LOG_MODULE_DATA("Module index      %d\n", key.index);

        if ((key.location >= (uint32_t)locationMax) || (key.index >= MAX_NUM_MODULES)) {
            LOG_ERROR("parse_param_names: key out of bounds location=%u index=%u\n", key.location, key.index);
            break;
        }
        tModule * module = get_module_slot(key.slot, key.location, key.index);

        moduleLength = read_bits(buff, subOffset, 8);
        LOG_MODULE_DATA("Module length     %d\n\n", moduleLength);

        // notes §10
        for (j = 0; (j + 3) <= (int)moduleLength;) {
            uint32_t entryStart = *subOffset;   // for the diagnostic dump below, if it comes to that
            isString    = read_bits(buff, subOffset, 8);
            LOG_MODULE_DATA("IsString     %d\n", isString);
            paramLength = read_bits(buff, subOffset, 8);
            LOG_MODULE_DATA("ParamLen     %d\n", paramLength);
            paramIndex  = read_bits(buff, subOffset, 8);
            LOG_MODULE_DATA("Param Index  %d\n", paramIndex);
            j          += 3;

            // notes §11
            if (isString != 1) {
                LOG_DEBUG("param names: module %u record type %u is not a name list, skipping its %u bytes\n",
                          key.index, isString, moduleLength);
                break;
            }

            // notes §12
            if ((paramLength > 0) && ((j + (int)(paramLength - 1)) > (int)moduleLength)) {
                uint32_t dumpStart        = BIT_TO_BYTE(entryStart);
                char     dump[3 * 24 + 1] = {0};

                for (uint32_t d = 0; d < 24; d++) {
                    uint32_t at = BYTE_TO_BIT(dumpStart + d);

                    snprintf(&dump[d * 3], 4, "%02x ", read_bits(buff, &at, 8));
                }

                LOG_ERROR("param name payload %u overruns module section (%d of %u used), stopping\n",
                          paramLength - 1, j, moduleLength);
                LOG_ERROR("  module index %u, entry started at byte %u, isString %u paramIndex %u\n",
                          key.index, dumpStart, isString, paramIndex);
                LOG_ERROR("  bytes from there: %s\n", dump);
                EXIT_IN_DEBUG();
                break;
            }
            LOG_MODULE_DATA("Param name: ");

            if (paramLength > 0) {
                numLabels = (paramLength - 1) / PROTOCOL_PARAM_NAME_SIZE;

                // notes §13
                bool skipParam = false;

                if (module == NULL) {
                    // A name for a module the patch never declared. The section still has to be
                    // stepped over; storing it has nowhere to go.
                    LOG_WARNING("param names for absent module index %u, skipping\n", key.index);
                    skipParam = true;
                } else if (numLabels > MAX_NUM_LABELS) {
                    LOG_ERROR("numLabels %u exceeds maximum %u for param %u, skipping\n", numLabels, MAX_NUM_LABELS, paramIndex);
                    EXIT_IN_DEBUG();
                    skipParam = true;
                } else if (paramIndex >= MAX_NUM_PARAMETERS) {
                    LOG_WARNING("paramIndex %u exceeds maximum %u, skipping\n", paramIndex, MAX_NUM_PARAMETERS);
                    skipParam = true;
                } else if (sizeof(module->paramName[0]) < (numLabels * PROTOCOL_PARAM_NAME_SIZE)) {
                    LOG_ERROR("paramName array too small for %u labels, skipping\n", numLabels);
                    EXIT_IN_DEBUG();
                    skipParam = true;
                }

                if (skipParam) {
                    for (k = 0; k < (int)(paramLength - 1); k++) {
                        read_bits(buff, subOffset, 8);
                    }

                    j += paramLength - 1;
                    continue;
                }
                memset(&module->paramName[paramIndex], 0, sizeof(module->paramName[0]));

                module->paramNumLabels[paramIndex] = numLabels;

                for (labelIndex = 0; labelIndex < numLabels; labelIndex++) {
                    module->paramNameSet[paramIndex][labelIndex] = true;

                    for (k = 0; k < PROTOCOL_PARAM_NAME_SIZE; k++) {
                        uint8_t ch = read_bits(buff, subOffset, 8);

                        if ((ch >= 0x20) && (ch <= 0x7f)) {
                            LOG_MODULE_DATA_DIRECT("%c", ch);
                        } else {
                            LOG_MODULE_DATA_DIRECT(" ");
                        }
                        module->paramName[paramIndex][labelIndex][k] = ch;
                    }
                }

                j                                 += paramLength - 1;
            }
            LOG_MODULE_DATA_DIRECT(";\n");
        }

        // Square the section up. The entries need not account for every byte the module declared -
        // this patch leaves one over - and the next section starts at moduleLength regardless, so
        // anything unread has to be stepped past rather than left to shift everything after it.
        for ( ; j < (int)moduleLength; j++) {
            read_bits(buff, subOffset, 8);
        }
    }
}

// notes §27 - one name entry: isString, length, parameter index, then the labels
static uint32_t write_param_name_entry(uint8_t * buff, uint32_t * bitPos, uint32_t paramIndex, const char * label) {
    uint32_t paramLength = 1u + PROTOCOL_PARAM_NAME_SIZE;

    write_bit_stream(buff, bitPos, 8, 1);  // isString
    write_bit_stream(buff, bitPos, 8, paramLength);
    write_bit_stream(buff, bitPos, 8, paramIndex);

    for (uint32_t k = 0; k < PROTOCOL_PARAM_NAME_SIZE; k++) {
        write_bit_stream(buff, bitPos, 8, (uint8_t)label[k]);
    }

    return 3u + PROTOCOL_PARAM_NAME_SIZE;
}

// notes §27 - the morph groups' names, all eight, as the G2 writes them: a stored name, else "Group n"
static void write_morph_group_names(const tModule * module, uint8_t * buff, uint32_t * bitPos, uint32_t * nameCount) {
    uint32_t moduleLengthBitPos = 0;
    uint32_t moduleLength       = 0;

    (*nameCount)++;
    write_bit_stream(buff, bitPos, 8, module->key.index);
    moduleLengthBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 8, 0);  // Populated later

    for (uint32_t group = 0; group < NUM_MORPHS; group++) {
        uint32_t param                               = NUM_MORPHS + group; // the names sit on parameters 8-15
        char     label[PROTOCOL_PARAM_NAME_SIZE + 1] = {0};

        if (module->paramNumLabels[param] > 0u) {
            memcpy(label, module->paramName[param][0], PROTOCOL_PARAM_NAME_SIZE);
        } else {
            snprintf(label, sizeof(label), "Group %u", (unsigned)(group + 1u));
        }
        moduleLength += write_param_name_entry(buff, bitPos, param, label);
    }

    write_bit_stream(buff, &moduleLengthBitPos, 8, moduleLength);
}

void write_param_names(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos) {
    uint32_t nameCount          = 0;
    uint32_t sizeBitPos         = 0;
    uint32_t nameCountBitPos    = 0;
    uint32_t moduleLengthBitPos = 0;
    uint32_t moduleLength       = 0;
    bool     moduleHasNames     = false;
    uint32_t paramCount         = 0;
    uint32_t j                  = 0;
    uint32_t k                  = 0;
    uint32_t labelIndex         = 0;
    uint32_t numLabels          = 0;
    uint32_t paramLength        = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_PARAM_NAMES);

    sizeBitPos      = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    write_bit_stream(buff, bitPos, 2, location);

    nameCountBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 8, 0);  // Populated later

    LOG_MODULE_DATA("Write param names for location %d\n", location);

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(slot, location, i);

        if (!module->active || kept_off_device(slot, location, i)) {
            continue;
        }

        if ((location == locationMorph) && (i == (uint32_t)patchModuleMorph)) {
            write_morph_group_names(module, buff, bitPos, &nameCount);
            continue;
        }
        paramCount = module->actualParamCount;

        if (paramCount > 0) {
            moduleHasNames = false;

            for (j = 0; j < paramCount; j++) {
                for (labelIndex = 0; labelIndex < MAX_NUM_LABELS; labelIndex++) {
                    if (module->paramNameSet[j][labelIndex] == true) {
                        moduleHasNames = true;
                        break;
                    }
                }

                if (moduleHasNames) {
                    break;
                }
            }

            if (moduleHasNames) {
                nameCount++;
                write_bit_stream(buff, bitPos, 8, module->key.index);

                moduleLengthBitPos = *bitPos;
                write_bit_stream(buff, bitPos, 8, 0);  // Populated later

                moduleLength       = 0;

                for (j = 0; j < paramCount; j++) {
                    numLabels = module->paramNumLabels[j];

                    if (numLabels > 0) {
                        paramLength   = 1 + (numLabels * PROTOCOL_PARAM_NAME_SIZE);

                        write_bit_stream(buff, bitPos, 8, 1);  // isString
                        write_bit_stream(buff, bitPos, 8, paramLength);
                        write_bit_stream(buff, bitPos, 8, j);  // paramIndex

                        moduleLength += 3;

                        for (labelIndex = 0; labelIndex < numLabels; labelIndex++) {
                            LOG_MODULE_DATA("Write param Name: ");

                            for (k = 0; k < PROTOCOL_PARAM_NAME_SIZE; k++) {
                                if ((module->paramName[j][labelIndex][k] >= 0x20) && (module->paramName[j][labelIndex][k] <= 0x7f)) {
                                    LOG_MODULE_DATA_DIRECT("%c", module->paramName[j][labelIndex][k]);
                                } else {
                                    LOG_MODULE_DATA_DIRECT(" ");
                                }
                                write_bit_stream(buff, bitPos, 8, module->paramName[j][labelIndex][k]);
                            }

                            LOG_MODULE_DATA_DIRECT(";\n");
                        }

                        moduleLength += paramLength - 1;
                    }
                }

                write_bit_stream(buff, &moduleLengthBitPos, 8, moduleLength);
            }
        }
    }

    *bitPos = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &nameCountBitPos, 8, nameCount);
    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void parse_module_names(uint32_t slot, uint8_t * buff, uint32_t * subOffset) {
    tModuleKey key   = {0};
    uint32_t   i     = 0;
    char       name[CLAVIA_NAME_SIZE + 1];

    LOG_MODULE_DATA("Module names\n");

    key.slot     = slot;
    key.location = read_bits(buff, subOffset, 2);
    read_bits(buff, subOffset, 6);
    LOG_MODULE_DATA("Location 0x%x\n", key.location);
    uint32_t   items = read_bits(buff, subOffset, 8);
    LOG_MODULE_DATA("Items %u\n", items);

    for (i = 0; i < items; i++) {
        key.index = read_bits(buff, subOffset, 8);
        read_clavia_string(buff, subOffset, name, sizeof(name));

        tModule * module = get_module(key);

        if (module != NULL) {
            COPY_STRING(module->name, name);
        }
    }
}

void write_module_names(uint32_t slot, tLocation location, uint8_t * buff, uint32_t * bitPos) {
    uint32_t moduleCount     = 0;
    uint32_t sizeBitPos      = 0;
    uint32_t itemCountBitPos = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_MODULE_NAMES);

    sizeBitPos      = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    write_bit_stream(buff, bitPos, 2, location);
    write_bit_stream(buff, bitPos, 6, 0);  // Unknown/reserved

    itemCountBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 8, 0);  // Populated later

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(slot, location, i);

        if (!module->active || kept_off_device(slot, location, i)) {
            continue;
        }

        if (module->name[0] != '\0') {
            moduleCount++;
            write_bit_stream(buff, bitPos, 8, module->key.index);
            write_clavia_string(buff, bitPos, module->name);
        }
    }

    *bitPos         = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &itemCountBitPos, 8, moduleCount);
    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void write_patch_notes(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    uint32_t sizeBitPos = 0;
    uint32_t i          = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_PATCH_NOTES);

    sizeBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);  // Populated later

    for (i = 0; i < gPatchNotesSize[slot]; i++) {
        write_bit_stream(buff, bitPos, 8, gPatchNotes[slot][i]);
    }

    *bitPos    = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

// notes §30 - the current-note section as the G2 or the file gave it, when it holds one whole; false for the default
static bool write_stored_current_note(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    if ((slot >= MAX_SLOTS) || (gNote2Size[slot] < 4u) || (gNote2Size[slot] > sizeof(gNote2[slot]))) {
        return false;
    }
    uint32_t at      = 21;   // past the last key event's note, attack and release
    uint32_t entries = read_bits(gNote2[slot], &at, 5) + 1u;
    uint32_t bits    = 26u + (entries * 21u);

    if (BIT_TO_BYTE_ROUND_UP(bits) > gNote2Size[slot]) {
        return false;
    }
    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_CURRENT_NOTE_2);
    write_bit_stream(buff, bitPos, 16, gNote2Size[slot]);

    for (uint32_t i = 0; i < gNote2Size[slot]; i++) {
        write_bit_stream(buff, bitPos, 8, gNote2[slot][i]);
    }

    return true;
}

void write_current_note_2(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    if (write_stored_current_note(slot, buff, bitPos)) {   // notes §30
        return;
    }
    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_CURRENT_NOTE_2);
    write_bit_stream(buff, bitPos, 16, 6);
    write_bit_stream(buff, bitPos, 8, 0x80);
    write_bit_stream(buff, bitPos, 8, 0x00);
    write_bit_stream(buff, bitPos, 8, 0x00);
    write_bit_stream(buff, bitPos, 8, 0x20);
    write_bit_stream(buff, bitPos, 8, 0x00);
    write_bit_stream(buff, bitPos, 8, 0x00);
}

void write_current_note_2_perf(uint32_t slot, uint8_t * buff, uint32_t * bitPos) {
    uint32_t voiceCount = gPatchDescr[slot].voiceCount;
    uint32_t n          = voiceCount + 1;   // voice list entries = voiceCount + 1
    uint32_t sizeBitPos = 0;

    if (write_stored_current_note(slot, buff, bitPos)) {   // notes §30
        return;
    }
    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_CURRENT_NOTE_2);

    sizeBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);

    write_bit_stream(buff, bitPos, 7, 64);  // last note: MIDI 64, no attack/release
    write_bit_stream(buff, bitPos, 7, 0);
    write_bit_stream(buff, bitPos, 7, 0);

    write_bit_stream(buff, bitPos, 5, voiceCount);  // count-1 field = voiceCount

    for (uint32_t i = 0; i < n; i++) {
        write_bit_stream(buff, bitPos, 7, 64);
        write_bit_stream(buff, bitPos, 7, 0);
        write_bit_stream(buff, bitPos, 7, 0);
    }

    *bitPos    = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));

    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void store_note2(uint32_t slot, uint8_t * buff, uint32_t * bitPos, uint32_t count) {
    uint32_t safeCount = 0;
    uint32_t i         = 0;

    if (slot >= MAX_SLOTS) {
        return;
    }
    safeCount        = (count < sizeof(gNote2[slot])) ? count : (uint32_t)sizeof(gNote2[slot]);

    for (i = 0; i < safeCount; i++) {
        gNote2[slot][i] = read_bits(buff, bitPos, 8);
    }

    gNote2Size[slot] = safeCount;
    gNote2Seq[slot]++;
    atomic_fetch_add(&gNote2Updates, 1);
}

void store_patch_notes(uint32_t slot, uint8_t * buff, uint32_t * bitPos, uint32_t count) {
    uint32_t notesSize = 0;
    uint32_t i         = 0;

    if (slot >= MAX_SLOTS) {
        return;
    }
    notesSize             = count;

    if (notesSize > sizeof(gPatchNotes[0]) - 1) {
        LOG_ERROR("Patch notes size %u exceeds limit\n", notesSize);
        notesSize = (uint32_t)(sizeof(gPatchNotes[0]) - 1);
    }
    gPatchNotesSize[slot] = 0;
    memset(gPatchNotes[slot], 0, sizeof(gPatchNotes[0]));

    for (i = 0; i < notesSize; i++) {
        gPatchNotes[slot][i] = read_bits(buff, bitPos, 8);
    }

    gPatchNotesSize[slot] = notesSize;
}

int parse_synth_settings(uint8_t * buff, int length) {
    uint32_t bitPos = 0;
    int      i      = 0;

    if (buff == NULL) {
        return EXIT_FAILURE;
    }
    read_clavia_string(buff, &bitPos, gSynthSettings.name, sizeof(gSynthSettings.name));

    gGlobalSettings.perfMode         = read_bits(buff, &bitPos, 1);
    read_bits(buff, &bitPos, 5);  // Unused
    gSynthSettings.patchSortMode     = read_bits(buff, &bitPos, 2);
    read_bits(buff, &bitPos, 6);  // perfSortMode - unused
    gSynthSettings.perfSortMode      = read_bits(buff, &bitPos, 2);
    gSynthSettings.perfBank          = read_bits(buff, &bitPos, 8);
    gSynthSettings.perfLocation      = read_bits(buff, &bitPos, 8);
    gSynthSettings.memoryProtect     = read_bits(buff, &bitPos, 1);
    read_bits(buff, &bitPos, 7);

    for (i = 0; i < 4; i++) {
        gSynthSettings.midiChanSlot[i] = read_bits(buff, &bitPos, 8);
    }

    gSynthSettings.globalChan        = read_bits(buff, &bitPos, 8);
    gSynthSettings.sysexId           = read_bits(buff, &bitPos, 8);
    gSynthSettings.localOn           = read_bits(buff, &bitPos, 1);
    read_bits(buff, &bitPos, 7);
    read_bits(buff, &bitPos, 6);
    gSynthSettings.progChangeRcv     = read_bits(buff, &bitPos, 1);
    gSynthSettings.progChangeSnd     = read_bits(buff, &bitPos, 1);
    read_bits(buff, &bitPos, 6);

    gSynthSettings.controllersRcv    = read_bits(buff, &bitPos, 1);
    gSynthSettings.controllersSnd    = read_bits(buff, &bitPos, 1);

    read_bits(buff, &bitPos, 1);
    gSynthSettings.sendClock         = read_bits(buff, &bitPos, 1);
    gSynthSettings.receiveClock      = !read_bits(buff, &bitPos, 1);      // Note that this one is inverted. Is more of an ignore-external-clock
    read_bits(buff, &bitPos, 5);

    gSynthSettings.tuneCent          = (int8_t)read_bits(buff, &bitPos, 8);
    gSynthSettings.globalShiftActive = read_bits(buff, &bitPos, 1);
    read_bits(buff, &bitPos, 7);
    gSynthSettings.globalOctaveShift = (int8_t)read_bits(buff, &bitPos, 8);
    gSynthSettings.tuneSemi          = (int8_t)read_bits(buff, &bitPos, 8);

    read_bits(buff, &bitPos, 8);                                         // vibratoRate - unused, it's a parameter instead
    gSynthSettings.pedalPolarity     = read_bits(buff, &bitPos, 1);      // Bit 0. Next bit is always 1. 1 = closed, 0 = open
    read_bits(buff, &bitPos, 7);
    gSynthSettings.pedalGain         = read_bits(buff, &bitPos, 8);

    LOG_DEBUG("Name=%s\n",
              gSynthSettings.name);
    LOG_DEBUG("MIDI chan A=%u B=%u C=%u D=%u Global=%u SysexID=%u\n",
              gSynthSettings.midiChanSlot[0], gSynthSettings.midiChanSlot[1],
              gSynthSettings.midiChanSlot[2], gSynthSettings.midiChanSlot[3],
              gSynthSettings.globalChan, gSynthSettings.sysexId);
    LOG_DEBUG("LocalOn=%u MemProt=%u ProgRcv=%u ProgSnd=%u CtrlRcv=%u CtrlSnd=%u\n",
              gSynthSettings.localOn, gSynthSettings.memoryProtect,
              gSynthSettings.progChangeRcv, gSynthSettings.progChangeSnd,
              gSynthSettings.controllersRcv, gSynthSettings.controllersSnd);
    LOG_DEBUG("SendClock=%u ReceiveClock=%u TuneCent=%d TuneSemi=%d OctShift=%d ShiftActive=%u\n",
              gSynthSettings.sendClock, gSynthSettings.receiveClock,
              gSynthSettings.tuneCent, gSynthSettings.tuneSemi,
              gSynthSettings.globalOctaveShift, gSynthSettings.globalShiftActive);
    LOG_DEBUG("PedalPol=%u PedalGain=%u PerfMode=%u PerfBank=%u PerfLoc=%u\n",
              gSynthSettings.pedalPolarity, gSynthSettings.pedalGain,
              gGlobalSettings.perfMode, gSynthSettings.perfBank, gSynthSettings.perfLocation);
    LOG_DEBUG("Patch Sort Mode=%u Perf Sort Mode=%u\n",
              gSynthSettings.patchSortMode, gSynthSettings.perfSortMode);

    return EXIT_SUCCESS;
}

int parse_performance_settings(uint8_t * buff, int length) {
    uint32_t bitPos      = 0;
    int      i           = 0;

    if (buff == NULL) {
        return EXIT_FAILURE;
    }
    memset(gGlobalSettings.perfName, 0, sizeof(gGlobalSettings.perfName));
    read_clavia_string(buff, &bitPos, gGlobalSettings.perfName, sizeof(gGlobalSettings.perfName));
    LOG_DEBUG("Performance Name     = '%s'\n", gGlobalSettings.perfName);

    uint32_t rangeEnable = 0;

    // notes §26 - from here the same section a .prf2 holds: 0x11, its length, category, ...
    read_bits(buff, &bitPos, 8);                                           // 0x11
    read_bits(buff, &bitPos, 16);                                          // length
    gPerfSettings.category             = (uint8_t)read_bits(buff, &bitPos, 8);
    read_bits(buff, &bitPos, 4);                                           // slot focus, high bits
    gGlobalSettings.selectedSlot       = read_bits(buff, &bitPos, 2);
    LOG_DEBUG("SelectedSlot         = %u\n", gGlobalSettings.selectedSlot);
    gPerfSettings.performancePages     = (uint8_t)read_bits(buff, &bitPos, 2);
    rangeEnable                        = read_bits(buff, &bitPos, 8);
    LOG_DEBUG("RangeEnable          = %u\n", rangeEnable);
    gPerfSettings.keyboardRange        = (uint8_t)(rangeEnable != 0u); // notes §26 - the file's byte after the slot
    gGlobalSettings.masterClock        = read_bits(buff, &bitPos, 8);  // This is used whether we're in performance mode or not. It's shared with non-perf mode
    LOG_DEBUG("MasterClock          = %u\n", gGlobalSettings.masterClock);
    gPerfSettings.clockKeyboardTrig    = (uint8_t)read_bits(buff, &bitPos, 8);
    LOG_DEBUG("ClockKeyboardTrig    = %u\n", gPerfSettings.clockKeyboardTrig);
    gGlobalSettings.masterClockRunning = read_bits(buff, &bitPos, 8);
    LOG_DEBUG("MasterClockRun       = %u\n", gGlobalSettings.masterClockRunning);
    read_bits(buff, &bitPos, 8);
    read_bits(buff, &bitPos, 8);

    for (i = 0; i < MAX_SLOTS; i++) {
        read_clavia_string(buff, &bitPos, gGlobalSettings.slot[i].patchName, sizeof(gGlobalSettings.slot[i].patchName));
        gGlobalSettings.slot[i].enabled       = read_bits(buff, &bitPos, 8);
        gPerfSettings.slot[i].keyboardEnabled = (uint8_t)read_bits(buff, &bitPos, 8);
        gPerfSettings.slot[i].holdEnabled     = (uint8_t)read_bits(buff, &bitPos, 8);
        gPerfSettings.slot[i].bank            = (uint8_t)read_bits(buff, &bitPos, 8);
        gPerfSettings.slot[i].patch           = (uint8_t)read_bits(buff, &bitPos, 8);
        gPerfSettings.slot[i].rangeLower      = (uint8_t)read_bits(buff, &bitPos, 8);
        gPerfSettings.slot[i].rangeUpper      = (uint8_t)read_bits(buff, &bitPos, 8);
        LOG_DEBUG("Slot %d:\n", i);
        LOG_DEBUG("  PatchName         = '%s'\n", gGlobalSettings.slot[i].patchName);
        LOG_DEBUG("  Active            = %u\n", gGlobalSettings.slot[i].enabled);
        LOG_DEBUG("  Key               = %u\n", gPerfSettings.slot[i].keyboardEnabled);
        LOG_DEBUG("  Hold              = %u\n", gPerfSettings.slot[i].holdEnabled);
        LOG_DEBUG("  BankIndex         = %u\n", 0);
        LOG_DEBUG("  PatchIndex        = %u\n", 0);
        LOG_DEBUG("  RangeLower        = %u\n", gPerfSettings.slot[i].rangeLower);
        LOG_DEBUG("  RangeUpper        = %u\n", gPerfSettings.slot[i].rangeUpper);

        gPerfSettings.slot[i].midiChannel     = (uint8_t)read_bits(buff, &bitPos, 8);
        read_bits(buff, &bitPos, 16);   // 0, 0
    }

    return EXIT_SUCCESS;
}

// Set while the reply to send_get_midi_cc() is being parsed. That reply carries ONE RECORD PER
// SLOT in order, rather than a single event, so the records have to be filed by position instead of
// by the slot in the message header.
static bool gMidiCCSolicited = false;

void midi_cc_parse_set_solicited(bool solicited) {
    gMidiCCSolicited = solicited;
}

int parse_midi_cc(uint8_t * buff, int length, uint32_t slot) {
    uint32_t bitPos = 0;
    uint32_t record = 0;

    if (buff == NULL) {
        return EXIT_FAILURE;
    }

    // notes §14
    while ((BIT_TO_BYTE_ROUND_UP(bitPos) + 2) <= length) {
        uint32_t first    = read_bits(buff, &bitPos, 8);
        uint32_t ccNumVal = read_bits(buff, &bitPos, 8);
        uint32_t target   = (gMidiCCSolicited == true) ? record : slot;

        // WHETHER THE FIRST BYTE IS THE MIDI CHANNEL OR THE SLOT IS NOT SETTLED — both are 0 in
        // every sample seen so far, so nothing distinguishes them. It is logged rather than used.
        // If it is the slot, the sentinel records below will carry 1, 2 and 3.
        if (ccNumVal > 127) {
            LOG_DEBUG("MIDI CC: slot %u none (first byte 0x%02x, value 0x%02x)\n",
                      target, first, ccNumVal);
        } else if (target < MAX_SLOTS) {
            gLastDeviceMidiChan[target] = (int32_t)first;
            atomic_store(&gLastDeviceMidiCC[target], (int32_t)ccNumVal);
            gDeviceMidiCCCount++;
            LOG_INFO("MIDI CC %u %s slot %u (first byte 0x%02x)\n", ccNumVal,
                     (gMidiCCSolicited == true) ? "last seen by" : "received from synth on",
                     target, first);
        }
        record++;

        // Another record only follows if the sub-response byte repeats.
        if ((BIT_TO_BYTE_ROUND_UP(bitPos) + 1) > (uint32_t)length) {
            break;
        }

        if (read_bits(buff, &bitPos, 8) != SUB_RESPONSE_MIDI_CC) {
            break;
        }
    }
    return EXIT_SUCCESS;
}

int parse_patch_version(uint8_t * buff, int length) {
    uint32_t bitPos  = 0;
    uint8_t  slot    = 0;
    uint8_t  version = 0;

    if ((buff == NULL) || (length < 2)) {
        return EXIT_FAILURE;
    }
    slot    = read_bits(buff, &bitPos, 8);
    version = read_bits(buff, &bitPos, 8);

    if (slot < MAX_SLOTS) {
        if (version != gGlobalSettings.slot[slot].patchVersion) {
            gGlobalSettings.slot[slot].patchVersion = version;
        }
    } else if (slot == MAX_SLOTS) {
        if (version != gGlobalSettings.perfVersion) {
            gGlobalSettings.perfVersion = version;
        }
    } else {
        return EXIT_FAILURE;
    }
    LOG_DEBUG("Parsed patch version slot %u = 0x%02x or %u\n", slot, version, version);
    return EXIT_SUCCESS;
}

static int parse_patch_limited(uint32_t slot, uint8_t * buff, int length) {
    uint32_t bitOffset = 0;
    uint8_t  type      = 0;
    int16_t  count     = 0;
    uint32_t subOffset = 0;
    int      result    = EXIT_SUCCESS;

    if ((buff == NULL) || (length <= 0)) {
        return EXIT_FAILURE;
    }
    // notes §15
    database_write_lock();

    // notes §16
    if (slot < MAX_SLOTS) {
        gPatchGeneration[slot]++;
    }

    while (BIT_TO_BYTE(bitOffset) < length) {
        type      = read_bits(buff, &bitOffset, 8);
        count     = 0;
        subOffset = 0;

        if (type != SUB_RESPONSE_SEL_PARAM_PAGE) {
            // The loop guard only covers the type byte just read. The count is two more, so a
            // message that ends mid-header would read past `length` — the same mismatch between
            // guard and body that made parse_midi_cc() silently wrong.
            if ((BIT_TO_BYTE(bitOffset) + 2) > (uint32_t)length) {
                LOG_ERROR("parse_patch: truncated header for type 0x%02x, aborting\n", type);
                result = EXIT_FAILURE;
                goto done;
            }
            count = (int16_t)read_bits(buff, &bitOffset, 16);

            if (count < 0) {
                LOG_ERROR("parse_patch: negative count %d for type 0x%02x, aborting\n", count, type);
                result = EXIT_FAILURE;
                goto done;
            }

            if (BIT_TO_BYTE(bitOffset) + count > length) {
                LOG_ERROR("parse_patch: count %d for type 0x%02x would exceed buffer length %d, aborting\n",
                          count, type, length);
                result = EXIT_FAILURE;
                goto done;
            }
        }
        subOffset = bitOffset;

        LOG_MODULE_DATA("Type = 0x%x, Count = %d\n", type, count);

        switch (type) {
            case SUB_RESPONSE_MODULE_LIST:
                parse_module_list(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_CABLE_LIST:
                parse_cable_list(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_PARAM_LIST:
                parse_param_list(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_PARAM_NAMES:
                parse_param_names(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_MODULE_NAMES:
                parse_module_names(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_SEL_PARAM_PAGE:
                read_bits(buff, &bitOffset, 8);
                break;

            case SUB_RESPONSE_PATCH_DESCRIPTION:
            {
                LOG_DEBUG("Patch Descr\n");
                parse_patch_descr(slot, buff, &subOffset);
                break;
            }

            case SUB_RESPONSE_MORPH_PARAMS:
                parse_morph_params(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_KNOBS:
                parse_knobs(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_CONTROLLERS:
                parse_controllers(slot, buff, &subOffset);
                break;

            case SUB_RESPONSE_CURRENT_NOTE_2:
                LOG_DEBUG("Current note 2\n");
                store_note2(slot, buff, &subOffset, (uint32_t)count);
                break;

            case SUB_RESPONSE_PATCH_NOTES:
                LOG_DEBUG("Patch notes\n");
                store_patch_notes(slot, buff, &subOffset, (uint32_t)count);
                break;

            default:
                LOG_DEBUG("Unprocessed type 0x%02x\n", type);
                break;
        }
        bitOffset += SIGNED_BYTE_TO_BIT(count);
    }
done:
    ensure_patch_volume(slot, MISSING_PATCH_VOLUME);    // notes §23
    // ONE EXIT, so the unlock cannot be skipped. The three aborts above used to return straight out
    // of the middle of the parse; with a lock held that is not an early return, it is a deadlock the
    // next time anything asks to draw.
    database_write_unlock();

    return result;
}

int parse_patch(uint32_t slot, uint8_t * buff, int length) {
    const uint8_t * outer  = protocol_read_limit(((buff != NULL) && (length > 0)) ? (buff + length) : buff);
    int             result = parse_patch_limited(slot, buff, length);

    (void)protocol_read_limit(outer);
    return result;
}

static int parse_perf_limited(uint8_t * buff, int length) {
    bool     slotOpen    = false;
    uint32_t bitOffset   = 0;
    uint32_t currentSlot = 0;
    uint8_t  headerType  = 0;
    uint8_t  selSlotByte = 0;
    uint32_t selSlot     = 0;
    uint8_t  type        = 0;
    int16_t  count       = 0;
    uint32_t subOffset   = 0;
    uint32_t slot        = 0;
    uint8_t  enabled     = 0;

    if ((buff == NULL) || (length <= 0)) {
        return EXIT_FAILURE;
    }
    headerType                         = (uint8_t)read_bits(buff, &bitOffset, 8);

    if (headerType != 0x11) {
        LOG_ERROR("parse_perf: expected perf header 0x11, got 0x%02x\n", headerType);
        return EXIT_FAILURE;
    }
    read_bits(buff, &bitOffset, 16);                                   // notes §26 - the section's length
    gPerfSettings.category             = (uint8_t)read_bits(buff, &bitOffset, 8);
    selSlotByte                        = (uint8_t)read_bits(buff, &bitOffset, 8);
    selSlot                            = (uint32_t)(selSlotByte / 4);
    gPerfSettings.performancePages     = (uint8_t)(selSlotByte & 0x03u);

    if (selSlot < MAX_SLOTS) {
        gSlot = selSlot;
    }
    gPerfSettings.keyboardRange        = (uint8_t)read_bits(buff, &bitOffset, 8); // notes §26 - Key Range
    gGlobalSettings.masterClock        = (uint8_t)read_bits(buff, &bitOffset, 8);
    gPerfSettings.clockKeyboardTrig    = (uint8_t)read_bits(buff, &bitOffset, 8);
    gGlobalSettings.masterClockRunning = (uint8_t)read_bits(buff, &bitOffset, 8);
    read_bits(buff, &bitOffset, 8);                                               // 0x00
    read_bits(buff, &bitOffset, 8);                                               // 0x00

    for (slot = 0; slot < MAX_SLOTS; slot++) {
        read_clavia_string(buff, &bitOffset, gGlobalSettings.slot[slot].patchName, sizeof(gGlobalSettings.slot[slot].patchName));

        LOG_DEBUG("Slot %u name '%s'\n", slot, gGlobalSettings.slot[slot].patchName);
        enabled                                  = (uint8_t)read_bits(buff, &bitOffset, 8); // IsSlotEnabled
        gGlobalSettings.slot[slot].enabled       = enabled;
        // notes §26 - the same record the G2 sends over USB (parse_performance_settings())
        gPerfSettings.slot[slot].keyboardEnabled = (uint8_t)read_bits(buff, &bitOffset, 8);
        gPerfSettings.slot[slot].holdEnabled     = (uint8_t)read_bits(buff, &bitOffset, 8);
        gPerfSettings.slot[slot].bank            = (uint8_t)read_bits(buff, &bitOffset, 8);
        gPerfSettings.slot[slot].patch           = (uint8_t)read_bits(buff, &bitOffset, 8);
        gPerfSettings.slot[slot].rangeLower      = (uint8_t)read_bits(buff, &bitOffset, 8);
        gPerfSettings.slot[slot].rangeUpper      = (uint8_t)read_bits(buff, &bitOffset, 8);

        gPerfSettings.slot[slot].midiChannel     = (uint8_t)read_bits(buff, &bitOffset, 8);
        read_bits(buff, &bitOffset, 16);                               // 0, 0
    }

    for (slot = 0; slot < MAX_SLOTS; slot++) {
        database_delete_cables_by_slot(slot);
        database_delete_modules_by_slot(slot);
        gMorphCount[slot]      = 0;
        gNote2Size[slot]       = 0;
        gControllerCount[slot] = 0;
        gPatchNotesSize[slot]  = 0;
        memset(&gPatchDescr[slot], 0, sizeof(gPatchDescr[0]));
        memset(&gKnobArray[slot], 0, sizeof(gKnobArray[0]));
        memset(gNote2[slot], 0, sizeof(gNote2[0]));
        memset(&gControllerArray[slot], 0, sizeof(gControllerArray[0]));
        memset(gPatchNotes[slot], 0, sizeof(gPatchNotes[0]));
    }

    while (BIT_TO_BYTE(bitOffset) < length) {
        type      = (uint8_t)read_bits(buff, &bitOffset, 8);
        count     = 0;
        subOffset = 0;

        if (type != SUB_RESPONSE_SEL_PARAM_PAGE) {
            // See parse_patch(): the guard covers the type byte only, the count is two more.
            if ((BIT_TO_BYTE(bitOffset) + 2) > (uint32_t)length) {
                LOG_ERROR("parse_perf: truncated header for type 0x%02x, aborting\n", type);
                return EXIT_FAILURE;
            }
            count = (int16_t)read_bits(buff, &bitOffset, 16);

            if (count < 0) {
                LOG_ERROR("parse_perf: negative count %d for type 0x%02x, aborting\n", count, type);
                return EXIT_FAILURE;
            }

            if (BIT_TO_BYTE(bitOffset) + count > length) {
                LOG_ERROR("parse_perf: count %d for type 0x%02x exceeds buffer, aborting\n", count, type);
                return EXIT_FAILURE;
            }
        }
        subOffset = bitOffset;

        // notes §29 - every slot opens with its description; the next one starts the next slot
        if (type == SUB_RESPONSE_PATCH_DESCRIPTION) {
            if (slotOpen == true) {
                currentSlot++;
            }
            slotOpen = true;

            if (currentSlot >= MAX_SLOTS) {
                LOG_ERROR("parse_perf: more than %u slots, stopping\n", (unsigned)MAX_SLOTS);
                return EXIT_FAILURE;
            }
        }

        switch (type) {
            case SUB_RESPONSE_MODULE_LIST:
                parse_module_list(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_CABLE_LIST:
                parse_cable_list(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_PARAM_LIST:
                parse_param_list(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_MODULE_NAMES:
                parse_module_names(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_PARAM_NAMES:
                parse_param_names(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_SEL_PARAM_PAGE:
                read_bits(buff, &bitOffset, 8);
                break;

            case SUB_RESPONSE_PATCH_DESCRIPTION:
                parse_patch_descr(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_MORPH_PARAMS:
                parse_morph_params(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_KNOBS:
                parse_knobs(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_CONTROLLERS:
                parse_controllers(currentSlot, buff, &subOffset);
                break;

            case SUB_RESPONSE_CURRENT_NOTE_2:
                store_note2(currentSlot, buff, &subOffset, (uint32_t)count);
                break;

            case SUB_RESPONSE_PATCH_NOTES:
                store_patch_notes(currentSlot, buff, &subOffset, (uint32_t)count);
                break;

            case SUB_RESPONSE_GLOBAL_KNOBS:
                parse_global_knobs(buff, &subOffset);
                break;

            default:
                LOG_DEBUG("parse_perf: unprocessed type 0x%02x slot %u\n", type, currentSlot);
                break;
        }
        bitOffset += SIGNED_BYTE_TO_BIT(count);
    }

    for (slot = 0; slot < MAX_SLOTS; slot++) {
        ensure_patch_volume(slot, MISSING_PATCH_VOLUME);    // notes §23
    }

    return EXIT_SUCCESS;
}

int parse_perf(uint8_t * buff, int length) {
    const uint8_t * outer  = protocol_read_limit(((buff != NULL) && (length > 0)) ? (buff + length) : buff);
    int             result = parse_perf_limited(buff, length);

    (void)protocol_read_limit(outer);
    return result;
}

void send_module_move_msg(tModule * module) {
    tMessageContent messageContent = {0};
    uint32_t        slot           = gSlot;

    messageContent.cmd                  = eMsgCmdMoveModule;
    messageContent.slot                 = slot;
    messageContent.moduleData.moduleKey = module->key;
    messageContent.moduleData.row       = module->row;
    messageContent.moduleData.column    = module->column;
    msg_send(&gToUsbThread, &messageContent);
}

void send_param_value(uint32_t slot, tModuleKey moduleKey, uint32_t paramIdx, uint32_t variation, uint32_t value) {
    tMessageContent msg = {0};

    msg.cmd                 = eMsgCmdSetValue;
    msg.slot                = slot;
    msg.paramData.moduleKey = moduleKey;
    msg.paramData.param     = paramIdx;
    msg.paramData.variation = variation;
    msg.paramData.value     = value;
    msg_send(&gToUsbThread, &msg);
}

// notes §17
void send_param_value_to_links(uint32_t slot, tModuleKey moduleKey, uint32_t paramIdx, uint32_t variation, uint32_t value) {
    tModule * module = get_module(moduleKey);

    if (module == NULL) {
        return;
    }

    for (uint32_t linked = 0; linked < VARIATION_INIT; linked++) {
        if ((linked == variation) || !variation_is_linked(slot, linked)) {
            continue;
        }
        uint32_t oldValue = module->param[linked][paramIdx].value;

        if (oldValue == value) {
            continue;
        }
        set_param_value(module, linked, paramIdx, (uint8_t)value);
        send_param_value(slot, moduleKey, paramIdx, linked, value);
        undo_push_param_change(moduleKey, paramIdx, linked, oldValue, value);
    }
}

// notes §18
void send_param_morph(uint32_t slot, tModuleKey moduleKey, uint32_t paramIdx, uint32_t morphGroup, uint32_t variation, uint32_t value) {
    tMessageContent msg = {0};

    msg.cmd                       = eMsgCmdSetParamMorph;
    msg.slot                      = slot;
    msg.paramMorphData.moduleKey  = moduleKey;
    msg.paramMorphData.param      = paramIdx;
    msg.paramMorphData.paramMorph = morphGroup;
    msg.paramMorphData.value      = value;
    msg.paramMorphData.negative   = 0;
    msg.paramMorphData.variation  = variation;
    msg_send(&gToUsbThread, &msg);
}

void send_mode_value(uint32_t slot, tModuleKey moduleKey, uint32_t modeIdx, uint32_t value) {
    tMessageContent msg = {0};

    msg.cmd                = eMsgCmdSetMode;
    msg.slot               = slot;
    msg.modeData.moduleKey = moduleKey;
    msg.modeData.mode      = modeIdx;
    msg.modeData.value     = value;
    msg_send(&gToUsbThread, &msg);
}

// SUB_COMMAND_SET_MUTATION_LOCK (0x90) - see its comment in defs.h. Confirmed on real hardware.
void send_mutation_lock_value(uint32_t slot, tModuleKey moduleKey, uint32_t locked) {
    tMessageContent msg = {0};

    msg.cmd                              = eMsgCmdSetMutationLock;
    msg.slot                             = slot;
    msg.moduleMutationLockData.moduleKey = moduleKey;
    msg.moduleMutationLockData.locked    = locked;
    msg_send(&gToUsbThread, &msg);
}

void send_custom_data_value(uint32_t slot, tModuleKey moduleKey) {
    tModule *       module    = get_module_slot(slot, moduleKey.location, moduleKey.index);

    if (module == NULL) {
        return;
    }
    uint32_t        variation = gPatchDescr[slot].activeVariation;
    tMessageContent msg       = {0};

    msg.cmd                     = eMsgCmdSetCustomData;
    msg.slot                    = slot;
    msg.customDataMsg.moduleKey = moduleKey;

    uint32_t        cdCount   = 0;
    uint32_t        paramIdx  = 0;
    uint32_t        listSize  = array_size_param_location_list();

    for (uint32_t ref = 0; ref < listSize && cdCount < 2; ref++) {
        if (paramLocationList[ref].moduleType != module->type) {
            continue;
        }

        if (paramLocationList[ref].type == paramTypeCustomData) {
            msg.customDataMsg.customData[cdCount++] = module->param[variation][paramIdx].value;
        }
        paramIdx++;
    }

    msg_send(&gToUsbThread, &msg);
}

void update_module_up_rates(void) {
    uint32_t slot        = gSlot;
    uint32_t location    = gLocation;
    bool     changesMade = false;

    if (undo_applying()) {
        return;   // undo.c notes §13
    }

    // Reset newUpRate for all modules in this slot/location
    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(slot, location, i);

        if (module->active) {
            module->newUpRate = 0;
        }
    }

    do {
        changesMade = false;

        for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
            tCable *   cable         = get_cable_slot(slot, location, i);

            if (cable == NULL || !cable->active) {
                continue;
            }
            tModuleKey fromModuleKey = {cable->key.slot, cable->key.location, cable->key.moduleFromIndex};
            tModuleKey toModuleKey   = {cable->key.slot, cable->key.location, cable->key.moduleToIndex};
            tModule *  fromModule    = get_module(fromModuleKey);
            tModule *  toModule      = get_module(toModuleKey);

            if ((fromModule != NULL) && (toModule != NULL)) {
                tConnectorDir fromConnector = (cable->key.linkType == cableLinkTypeFromInput) ? connectorDirIn : connectorDirOut;
                int           fromConnIndex = find_index_from_io_count(fromModule, fromConnector, cable->key.connectorFromIoCount);
                int           toConnIndex   = find_index_from_io_count(toModule, connectorDirIn, cable->key.connectorToIoCount);

                if ((fromConnIndex != -1) && (toConnIndex != -1) && (toModule->newUpRate == 0)) {
                    // notes §19
                    if (  (toModule->connector[toConnIndex].type != connectorTypeAudio)
                       && (  (fromModule->newUpRate == 1)
                          || (fromModule->connector[fromConnIndex].type == connectorTypeAudio))) {
                        toModule->newUpRate = 1;
                        changesMade         = true;
                    }
                }
            }
        }
    } while (changesMade);

    for (uint32_t i = 0; (i < MAX_NUM_MODULES) && !changesMade; i++) {
        tModule * module = get_module_slot(slot, location, i);

        changesMade = module->active && (module->newUpRate != module->upRate);
    }

    if (!changesMade) {
        return;
    }
    undo_begin_up_rates(slot, location);

    for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
        tModule * module = get_module_slot(slot, location, i);

        if (module->active && (module->newUpRate != module->upRate)) {
            tMessageContent messageContent = {0};

            module->upRate                      = module->newUpRate;
            messageContent.cmd                  = eMsgCmdSetModuleUpRate;
            messageContent.slot                 = slot;
            messageContent.moduleData.moduleKey = module->key;
            messageContent.moduleData.upRate    = module->upRate;
            msg_send(&gToUsbThread, &messageContent);

            // notes §20
            uint32_t        connectorCount = module_connector_count(module->type);

            for (uint32_t c = 0; c < connectorCount; c++) {
                if ((module->connector[c].dir != connectorDirOut) || (module->connector[c].type == connectorTypeAudio)) {
                    continue;
                }
                int          outIndex  = find_io_count_from_index(module, connectorDirOut, (int)c);
                tCableColour newColour = cable_colour_for_connector_type(effective_connector_type(module->connector[c].type, module->upRate));

                for (uint32_t j = 0; j < MAX_NUM_CABLES; j++) {
                    tCable * cable = get_cable_slot(slot, location, j);

                    if ((cable == NULL) || !cable->active) {
                        continue;
                    }

                    if (  (cable->key.moduleFromIndex == module->key.index)
                       && (cable->key.linkType == cableLinkTypeFromOutput)
                       && ((int)cable->key.connectorFromIoCount == outIndex)
                       && (cable->colour != (uint32_t)newColour)) {
                        cable->colour                           = (uint32_t)newColour;

                        tMessageContent cableMsg = {0};
                        cableMsg.cmd                            = eMsgCmdSetCableColour;   // a write would add it again
                        cableMsg.slot                           = slot;
                        cableMsg.cableData.location             = location;
                        cableMsg.cableData.moduleFromIndex      = cable->key.moduleFromIndex;
                        cableMsg.cableData.connectorFromIoIndex = cable->key.connectorFromIoCount;
                        cableMsg.cableData.moduleToIndex        = cable->key.moduleToIndex;
                        cableMsg.cableData.connectorToIoIndex   = cable->key.connectorToIoCount;
                        cableMsg.cableData.linkType             = cable->key.linkType;
                        cableMsg.cableData.colour               = (uint32_t)newColour;
                        msg_send(&gToUsbThread, &cableMsg);
                    }
                }
            }
        }
    }

    undo_commit_up_rates();
}

void write_global_knobs(uint8_t * buff, uint32_t * bitPos) {
    uint32_t sizeBitPos = 0;

    write_bit_stream(buff, bitPos, 8, SUB_RESPONSE_GLOBAL_KNOBS);

    sizeBitPos = *bitPos;
    write_bit_stream(buff, bitPos, 16, 0);   // Populated later

    write_bit_stream(buff, bitPos, 16, MAX_NUM_KNOBS);

    for (int i = 0; i < MAX_NUM_KNOBS; i++) {
        tGlobalKnob * gKnob = &gGlobalKnobArray[i];

        write_bit_stream(buff, bitPos, 1, gKnob->assigned ? 1 : 0);

        if (gKnob->assigned) {
            write_bit_stream(buff, bitPos, 2, gKnob->location);
            write_bit_stream(buff, bitPos, 8, gKnob->moduleIndex);
            write_bit_stream(buff, bitPos, 2, gKnob->isLed);
            write_bit_stream(buff, bitPos, 7, gKnob->paramIndex);
            write_bit_stream(buff, bitPos, 2, gKnob->slotIndex);
        }
    }

    *bitPos    = BYTE_TO_BIT(BIT_TO_BYTE_ROUND_UP(*bitPos));
    write_bit_stream(buff, &sizeBitPos, 16, BIT_TO_BYTE(*bitPos - sizeBitPos) - 2);
}

void write_slot_separator(uint8_t * buff, uint32_t * bitPos) {
    write_bit_stream(buff, bitPos, 8, 0x6f);
    write_bit_stream(buff, bitPos, 16, 0);
}

void write_perf_header(uint8_t * buff, uint32_t * bitPos) {
    //char slotName[CLAVIA_NAME_SIZE + 1] = {0};

    write_bit_stream(buff, bitPos, 8, 0x11);                 // notes §26
    uint32_t lengthPos = *bitPos;

    write_bit_stream(buff, bitPos, 16, 0);                   // the section's length, filled in at the end
    write_bit_stream(buff, bitPos, 8, gPerfSettings.category);
    write_bit_stream(buff, bitPos, 8, (uint8_t)((gSlot * 4) | (gPerfSettings.performancePages & 0x03u)));
    write_bit_stream(buff, bitPos, 8, gPerfSettings.keyboardRange ? 0x01 : 0x00);
    write_bit_stream(buff, bitPos, 8, gGlobalSettings.masterClock);
    write_bit_stream(buff, bitPos, 8, gPerfSettings.clockKeyboardTrig);
    write_bit_stream(buff, bitPos, 8, gGlobalSettings.masterClockRunning);
    write_bit_stream(buff, bitPos, 8, 0x00);
    write_bit_stream(buff, bitPos, 8, 0x00);

    for (uint32_t slot = 0; slot < MAX_SLOTS; slot++) {
        if (gGlobalSettings.slot[slot].patchName[0] == '\0') {
            write_clavia_string(buff, bitPos, "No name");
        } else {
            write_clavia_string(buff, bitPos, gGlobalSettings.slot[slot].patchName);
        }
        // notes §26 - enabled, Keyboard, Hold, bank, patch, range low and high, the slot's MIDI channel, two zeros
        write_bit_stream(buff, bitPos, 8, gGlobalSettings.slot[slot].enabled ? 0x01 : 0x00);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].keyboardEnabled ? 0x01 : 0x00);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].holdEnabled ? 0x01 : 0x00);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].bank);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].patch);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].rangeLower);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].rangeUpper);
        write_bit_stream(buff, bitPos, 8, gPerfSettings.slot[slot].midiChannel);
        write_bit_stream(buff, bitPos, 8, 0x00);
        write_bit_stream(buff, bitPos, 8, 0x00);
    }

    write_bit_stream(buff, &lengthPos, 16, BIT_TO_BYTE(*bitPos - lengthPos) - 2);
}

// notes §21
bool write_bank_upload_file(const char * filepath, const char * typeLabel, const uint8_t * content, uint32_t contentLen) {
    FILE * file         = NULL;
    char   charBuff[64] = {0};
    char   eol[]        = {0x0d, 0x0a, 0x00};

    if ((content == NULL) || (contentLen == 0)) {
        LOG_ERROR("write_bank_upload_file: empty content\n");
        return false;
    }
    file        = fopen(filepath, "wb");

    if (!file) {
        LOG_ERROR("Error opening file %s\n", filepath);
        return false;
    }
    snprintf(charBuff, sizeof(charBuff) - 1, "Version=Nord Modular G2 File Format 1");
    fwrite(charBuff, 1, strlen(charBuff), file);
    fwrite(eol, 1, strlen(eol), file);
    snprintf(charBuff, sizeof(charBuff) - 1, "Type=%s", typeLabel);
    fwrite(charBuff, 1, strlen(charBuff), file);
    fwrite(eol, 1, strlen(eol), file);
    snprintf(charBuff, sizeof(charBuff) - 1, "Version=%u", content[0]);  // matches the version byte already embedded in content
    fwrite(charBuff, 1, strlen(charBuff), file);
    fwrite(eol, 1, strlen(eol), file);
    snprintf(charBuff, sizeof(charBuff) - 1, "Info=BUILD 320");
    fwrite(charBuff, 1, strlen(charBuff), file);
    fwrite(eol, 1, strlen(eol), file);
    charBuff[0] = '\0';
    fwrite(charBuff, 1, 1, file);

    bool written = (fwrite(content, 1, contentLen, file) == contentLen) && (ferror(file) == 0);

    if ((fclose(file) != 0) || !written) {
        LOG_ERROR("write_bank_upload_file: could not write %s\n", filepath);
        (void)remove(filepath);    // half a patch; the name was new, so nothing of the user's
        return false;
    }
    return true;
}

// notes §22
bool read_bank_upload_file(const char * filepath, uint8_t * outContent, uint32_t outContentSize, uint32_t * outContentLen) {
    FILE *   file            = NULL;
    long     fileSize        = 0;
    uint32_t headerLen       = 0;
    uint32_t bodyLen         = 0;
    uint8_t  headerBuff[256] = {0};
    size_t   headerRead      = 0;

    *outContentLen = 0;
    file           = fopen(filepath, "rb");

    if (!file) {
        LOG_ERROR("read_bank_upload_file: could not open %s\n", filepath);
        return false;
    }
    fseek(file, 0, SEEK_END);
    fileSize       = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (fileSize <= 0) {
        LOG_ERROR("read_bank_upload_file: empty file %s\n", filepath);
        fclose(file);
        return false;
    }
    headerRead     = fread(headerBuff, 1, sizeof(headerBuff), file);

    for (headerLen = 0; headerLen < headerRead; headerLen++) {
        if (headerBuff[headerLen] == 0) {
            break;
        }
    }

    if (headerLen >= headerRead) {
        LOG_ERROR("read_bank_upload_file: no header terminator found in %s\n", filepath);
        fclose(file);
        return false;
    }
    headerLen++;  // skip the separator itself
    bodyLen        = (uint32_t)fileSize - headerLen;

    if (bodyLen > outContentSize) {
        LOG_ERROR("read_bank_upload_file: content length %u exceeds buffer %u\n", bodyLen, outContentSize);
        fclose(file);
        return false;
    }
    fseek(file, (long)headerLen, SEEK_SET);

    if (fread(outContent, 1, bodyLen, file) != bodyLen) {
        LOG_ERROR("read_bank_upload_file: short read on %s\n", filepath);
        fclose(file);
        return false;
    }
    fclose(file);
    *outContentLen = bodyLen;
    return true;
}

#ifdef __cplusplus
}
#endif


// notes §28 - a patch saved before format 22, brought up to date as the G2 brings it when it loads it

#define FORMAT_CURRENT_PARAMS    (22u)   // the first format with today's parameter laws
#define FORMAT_MUTATION_LOCKS    (23u)   // from here a file carries each module's Exclude From Mutation

// notes §28 - Glide Time under Shape 1, the old law's position to the new law's
static const uint8_t kGlideTimeFrom19[128] = {
    0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  2,  3,  3,  4,  5,  6,  6,  7,  8,  9,
    10, 10, 11, 12, 12, 13, 14, 15, 16, 16, 17, 18, 19, 19, 20, 21, 22, 22, 23, 24, 25, 25, 26, 27, 28, 28,
    29, 30, 30, 31, 32, 33, 33, 34, 35, 36, 37, 37, 38, 39, 40, 40, 41, 42, 43, 43, 44, 45, 45, 46, 47, 48,
    48, 49, 50, 51, 51, 52, 53, 54, 54, 55, 56, 57, 57, 58, 59, 60, 61, 61, 62, 63, 64, 65, 65, 66, 67, 68,
    68, 69, 70, 71, 71, 72, 73, 73, 74, 75, 76, 76, 77, 78, 79, 80, 81, 81, 82, 83, 84, 85, 85, 87
};

// notes §28 - a random-wave LFO's Rate, by its Range: 0 Sub, 1 Lo, 2 Hi, 3 BPM, 4 Clk
static uint32_t lfo_rate_from_19(uint32_t range, uint32_t x) {
    switch (range) {
        case 0:
            return (x > 63u) ? 127u : ((2u * x) + 1u);

        case 1:
        case 2:
            return (x > 115u) ? 127u : (x + 12u);

        case 3:

            if (x < 11u) {
                return (2u * x) + 12u;
            }

            if (x < 27u) {
                return (4u * x) - 8u;
            }

            if (x < 33u) {
                return (2u * x) + 44u;
            }
            return (x > 51u) ? 127u : (x + 76u);

        case 4:

            if (x < 48u) {
                return x + 8u;
            }
            return (x > 115u) ? 127u : (x + 12u);

        default:
            return x;
    }
}

// notes §28 - FltHP's Freq
static uint32_t flthp_freq_from_19(uint32_t x) {
    if (x > 110u) {
        return x;
    }
    uint32_t down = (x < 101u) ? 5u : 3u;

    return (x > down) ? (x - down) : 0u;
}

// notes §28 - the parameters whose morphs (and, first three, MIDI controllers) the newer format dropped
typedef struct {
    tModuleType type;
    uint8_t     param;
} tDroppedParam;

static const tDroppedParam kDroppedCtrl[]  = {
    {moduleTypeCtrlRcv, 0}, {moduleTypeCtrlSend, 0}, {moduleTypeCtrlSend, 1}
};

static const tDroppedParam kDroppedMorph[] = {
    {moduleTypeCtrlRcv,   0}, {moduleTypeCtrlRcv,   1}, {moduleTypeCtrlSend,  0}, {moduleTypeCtrlSend,    2},
    {moduleTypeNoteRcv,   0}, {moduleTypeNoteRcv,   1}, {moduleTypeNoteSend,  2}, {moduleTypeNoteZone,    0},
    {moduleTypeNoteZone,  1}, {moduleTypeNoteZone,  2}, {moduleTypeNoteZone,  3}, {moduleTypeNoteZone,    4},
    {moduleTypeNoteZone,  5}, {(tModuleType)0x8e,   1}, {(tModuleType)0x9c,   0}, {(tModuleType)0x92,  0x22},
    {(tModuleType)0x32,   2}, {(tModuleType)0xbc,   2}, {(tModuleType)0x2b,   1}, {(tModuleType)0x54,     4},
    {(tModuleType)0x9d,   1}, {(tModuleType)0x98,   1}, {(tModuleType)0x98,   2}, {(tModuleType)0x98,     3},
    {(tModuleType)0x98,   4}, {(tModuleType)0x98,   5}, {(tModuleType)0x98,   6}, {(tModuleType)0x98,     7},
    {(tModuleType)0x98,   8}, {(tModuleType)0x98,   9}, {(tModuleType)0x98,  10}, {(tModuleType)0x98,    11},
    {(tModuleType)0x98,  12}, {(tModuleType)0x98,  13}
};

static bool param_listed(const tDroppedParam * list, uint32_t count, tModuleType type, uint32_t param) {
    for (uint32_t i = 0; i < count; i++) {
        if ((list[i].type == type) && (list[i].param == param)) {
            return true;
        }
    }

    return false;
}

// notes §28 - the morph groups at [4] and [5] traded places: the morph module's dials (4, 5) and sources (12, 13)
static uint32_t morph_param_from_19(uint32_t param) {
    switch (param) {
        case 4:  return 5;

        case 5:  return 4;

        case 12: return 13;

        case 13: return 12;

        default: return param;
    }
}

// notes §28 - puts a value through a new law, each morph keeping the end point it reached
static void scale_param(tModule * module, uint32_t v, uint32_t param, uint32_t (*law)(uint32_t, uint32_t), uint32_t arg) {
    tParam * p   = &module->param[v][param];
    int32_t  old = p->value;
    int32_t  now = (int32_t)law(arg, (uint32_t)old);

    for (uint32_t m = 0; m < NUM_MORPHS; m++) {
        int32_t delta = (int8_t)p->morphRange[m];

        if (delta == 0) {
            continue;
        }
        int32_t end   = old + delta;

        end              = (end < 0) ? 0 : ((end > 127) ? 127 : end);
        int32_t moved = (int32_t)law(arg, (uint32_t)end) - now;

        p->morphRange[m] = (uint8_t)(int8_t)moved;
    }

    set_param_value(module, v, param, (uint32_t)now);
}

// The value stays, and a morph past the dial's end is trimmed to it
static uint32_t law_unchanged(uint32_t arg, uint32_t x) {
    (void)arg;
    return x;
}

static uint32_t law_flt_freq_from_19(uint32_t arg, uint32_t x) {
    (void)arg;
    return flthp_freq_from_19(x);
}

static uint32_t law_glide_from_21(uint32_t arg, uint32_t x) {
    (void)arg;
    return kGlideTimeFrom19[x & 0x7fu];
}

// notes §28 - the older formats, one step at a time

typedef struct {
    tModuleType type;
    uint8_t     param;
    uint8_t     value;
} tFormatParam;

// Parameters added at the end of a module's list (format 14), and what they start at
static const tFormatParam kAdded14[]        = {
    {moduleType4toOut,   2, 0}, {moduleType2toOut,   2, 0}, {moduleTypeMix4to1C,  9, 0}, {moduleTypeModAmt, 3, 1},
    {moduleTypeFltPhase, 8, 0}, {moduleTypeFltPhase, 9, 0}, {moduleTypeFltPhase, 10, 0}
};

// Mute became On/Off (format 15): the parameter that is now the other way round
static const tFormatParam kInverted15[]     = {
    {moduleType4toOut,     1, 0}, {moduleType2toOut,     1, 0}, {moduleTypeNoise,     1, 0}, {moduleTypeRect,       1, 0},
    {moduleTypeFxtoIn,     1, 0}, {moduleType2toIn,      1, 0}, {moduleType4toIn,     1, 0}, {moduleTypeOverdrive,  2, 0},
    {moduleTypeWaveWrap,   2, 0}, {moduleTypeStChorus,   2, 0}, {moduleTypeWahWah,    2, 0}, {moduleTypeReverb,     3, 0},
    {moduleTypeEq2Band,    3, 0}, {moduleTypeClip,       3, 0}, {moduleTypeFltLP,     3, 0}, {moduleTypeFlanger,    3, 0},
    {moduleTypeEqPeak,     3, 0}, {moduleTypeFltHP,      3, 0}, {moduleTypeNoiseGate, 3, 0}, {moduleTypePhaser,     3, 0},
    {moduleTypeLfoC,       4, 0}, {moduleTypeLfoShpA,    4, 0}, {moduleTypeOscD,      4, 0}, {moduleTypeDelayA,     4, 0},
    {moduleTypeOscC,       5, 0}, {moduleTypeLfoA,       5, 0}, {moduleTypeEq3band,   5, 0}, {moduleTypeOscA,       5, 0},
    {moduleTypeDigitizer,  5, 0}, {moduleTypeOscPM,      5, 0}, {moduleTypeFltMulti,  6, 0}, {moduleTypeFltNord,    6, 0},
    {moduleTypeFltPhase,   6, 0}, {moduleTypeCompress,   6, 0}, {moduleTypeOscString, 7, 0}, {moduleTypeFltComb,    7, 0},
    {moduleTypeLfoB,       7, 0}, {moduleTypeOscShpB,    8, 0}, {moduleTypeDelayB,    8, 0}, {moduleTypeOscPerc,    8, 0},
    {moduleTypeOscB,       9, 0}, {moduleTypeFltVoice,   9, 0}, {moduleTypeDlyStereo, 9, 0}, {moduleTypeOscShpA,   10, 0},
    {moduleTypeOscDual,   10, 0}, {moduleTypeDrumSynth, 15, 0}
};

// Amounts on the new level law (format 16)
static const tFormatParam kLevel16[]        = {
    {moduleTypeOscB,       3, 0}, {moduleTypeOscB,       5, 0}, {moduleTypeOscShpB,   3, 0}, {moduleTypeOscShpB,    5, 0},
    {moduleTypeOscString,  3, 0}, {moduleTypeOscString,  5, 0}, {moduleTypeOscShpA,   3, 0}, {moduleTypeOscShpA,    5, 0},
    {moduleTypeOscC,       7, 0}, {moduleTypeOscC,       4, 0}, {moduleTypeOscMaster, 4, 0}, {moduleTypeEq3band,    4, 0},
    {moduleTypeEqPeak,     4, 0}, {moduleTypeOscPerc,    4, 0}, {moduleTypeEq2Band,   2, 0}, {moduleTypeMixStereo,  0, 0},
    {moduleTypeMixStereo,  1, 0}, {moduleTypeMixStereo,  2, 0}, {moduleTypeMixStereo, 3, 0}, {moduleTypeMixStereo,  4, 0},
    {moduleTypeMixStereo,  5, 0}, {moduleTypeDrumSynth,  4, 0}, {moduleTypeDrumSynth, 5, 0}, {moduleTypeDrumSynth, 11, 0},
    {moduleTypeDrumSynth, 13, 0}, {moduleTypeDrumSynth, 14, 0}, {moduleTypeFltPhase,  7, 0}, {moduleTypeMix4to1S,   0, 0},
    {moduleTypeMix4to1S,   1, 0}, {moduleTypeMix4to1S,   2, 0}, {moduleTypeMix4to1S,  3, 0}, {moduleTypeLfoShpA,    3, 0},
    {moduleTypeLfoA,       3, 0}, {moduleTypeFltVoice,   3, 0}, {moduleTypeOscA,      3, 0}, {moduleTypeOscDual,    3, 0},
    {moduleTypeFltComb,    1, 0}, {moduleTypeFltComb,    6, 0}, {moduleTypeOscPM,     4, 0}, {moduleTypeOscPM,      6, 0},
    {moduleTypeLfoB,       1, 0}
};

// The same for mixer levels, by the Curve parameter named in `value`: a linear one (1) keeps its level
static const tFormatParam kMixLevel16[]     = {
    {moduleTypeMix4to1B, 0,  4}, {moduleTypeMix4to1B, 1,  4}, {moduleTypeMix4to1B, 2,  4}, {moduleTypeMix4to1B, 3,  4},
    {moduleTypeMix8to1B, 0,  8}, {moduleTypeMix8to1B, 1,  8}, {moduleTypeMix8to1B, 2,  8}, {moduleTypeMix8to1B, 3,  8},
    {moduleTypeMix8to1B, 4,  8}, {moduleTypeMix8to1B, 5,  8}, {moduleTypeMix8to1B, 6,  8}, {moduleTypeMix8to1B, 7,  8},
    {moduleTypeMix2to1B, 1,  4}, {moduleTypeMix2to1B, 3,  4}, {moduleTypeMix4to1C, 0,  9}, {moduleTypeMix4to1C, 1,  9},
    {moduleTypeMix4to1C, 2,  9}, {moduleTypeMix4to1C, 3,  9}, {moduleTypeMixFader, 0, 16}, {moduleTypeMixFader, 1, 16},
    {moduleTypeMixFader, 2, 16}, {moduleTypeMixFader, 3, 16}, {moduleTypeMixFader, 4, 16}, {moduleTypeMixFader, 5, 16},
    {moduleTypeMixFader, 6, 16}, {moduleTypeMixFader, 7, 16}, {moduleTypeMix1to1A, 0,  2}, {moduleTypeMix1to1S, 0,  2},
    {moduleTypeModAmt,   0,  2}, {moduleTypeMix2to1A, 0,  4}, {moduleTypeMix2to1A, 2,  4}
};

// Drop-downs that lost their upper settings (format 17)
static const tFormatParam kLimited17[]      = {
    {moduleTypeLfoC,      3, 3}, {moduleTypeLfoShpA, 1, 3}, {moduleTypeLfoA,   7, 3}, {moduleTypeLfoB,      2, 3},
    {moduleTypeDelayQuad, 8, 1}, {moduleTypeDelayA,  5, 1}, {moduleTypeDelayB, 4, 1}, {moduleTypeDlyStereo, 6, 1}
};

static const uint8_t      kLevelFrom15[128] = {
    0,    2,   2,   2,   3,   3,   3,   4,   4,   5,   5,   6,   6,   7,   8,   8,   9,   9,  10,  11,  11,  12,  13, 14, 14, 15,
    16,  16,  17,  18,  19,  20,  20,  21,  22,  23,  24,  24,  25,  26,  27,  28,  29,  30,  31,  32,  32,  33,  34, 35, 36, 37,
    38,  39,  40,  41,  42,  43,  45,  46,  47,  48,  49,  50,  51,  52,  53,  54,  56,  57,  58,  59,  60,  61,  63, 64, 65, 66,
    67,  68,  70,  71,  72,  73,  75,  76,  77,  78,  79,  81,  82,  83,  84,  86,  87,  88,  89,  91,  92,  93,  94, 96, 97, 98,
    99, 100, 102, 103, 104, 105, 107, 108, 109, 110, 112, 113, 114, 115, 116, 118, 119, 120, 121, 122, 123, 125, 126, 127
};

static uint32_t law_level_from_15(uint32_t arg, uint32_t x) {
    (void)arg;
    return kLevelFrom15[x & 0x7fu];
}

static void append_param(tModule * module, uint32_t param, uint32_t value) {
    if ((module->actualParamCount != param) || (param >= MAX_NUM_PARAMETERS)) {
        return;
    }

    for (uint32_t v = 0; v < NUM_VARIATIONS_USB; v++) {
        memset(&module->param[v][param], 0, sizeof(tParam));
        set_param_value(module, v, param, value);
    }

    module->actualParamCount++;
}

// Whether a knob or controller on this parameter stays, its number moved down past the one removed
static bool assignment_after_removal(uint32_t * param, uint32_t removed) {
    if (*param == removed) {
        return false;
    }

    if (*param > removed) {
        (*param)--;
    }
    return true;
}

static void remove_param(uint32_t slot, tModule * module, uint32_t param) {
    uint32_t count = module->actualParamCount;

    if ((param >= count) || (count > MAX_NUM_PARAMETERS)) {
        return;
    }
    uint32_t after = count - param - 1u;

    for (uint32_t v = 0; v < NUM_VARIATIONS_USB; v++) {
        memmove(&module->param[v][param], &module->param[v][param + 1u], after * sizeof(tParam));
        memset(&module->param[v][count - 1u], 0, sizeof(tParam));
    }

    memmove(&module->paramNumLabels[param], &module->paramNumLabels[param + 1u], after * sizeof(module->paramNumLabels[0]));
    memmove(&module->paramNameSet[param], &module->paramNameSet[param + 1u], after * sizeof(module->paramNameSet[0]));
    memmove(&module->paramName[param], &module->paramName[param + 1u], after * sizeof(module->paramName[0]));
    module->paramNumLabels[count - 1u] = 0;
    memset(&module->paramNameSet[count - 1u], 0, sizeof(module->paramNameSet[0]));
    memset(&module->paramName[count - 1u], 0, sizeof(module->paramName[0]));
    module->actualParamCount           = count - 1u;

    for (uint32_t k = 0; k < MAX_NUM_KNOBS; k++) {
        tKnob *       knob   = &gKnobArray[slot].knob[k];
        tGlobalKnob * global = &gGlobalKnobArray[k];

        if (  knob->assigned && (knob->isLed == 0u) && (knob->location == module->key.location)
           && (knob->moduleIndex == module->key.index)) {
            knob->assigned = assignment_after_removal(&knob->paramIndex, param);
        }

        if (  global->assigned && (global->isLed == 0u) && (global->slotIndex == slot)
           && (global->location == module->key.location) && (global->moduleIndex == module->key.index)) {
            global->assigned = assignment_after_removal(&global->paramIndex, param);
        }
    }

    uint32_t kept = 0;

    for (uint32_t c = 0; c < gControllerCount[slot]; c++) {
        tController ctrl = gControllerArray[slot].controller[c];

        if (  (ctrl.location == module->key.location) && (ctrl.moduleIndex == module->key.index)
           && (assignment_after_removal(&ctrl.paramIndex, param) == false)) {
            continue;
        }
        gControllerArray[slot].controller[kept++] = ctrl;
    }

    gControllerCount[slot] = kept;
}

// The cables on one connector go, and those on higher ones of the same kind move down by one
static void remove_connector(uint32_t slot, const tModule * module, uint32_t connector, bool output) {
    for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
        tCable * cable = get_cable_slot(slot, module->key.location, i);

        if ((cable == NULL) || !cable->active) {
            continue;
        }
        bool     from  = (cable->key.moduleFromIndex == module->key.index)
                         && ((cable->key.linkType == (uint32_t)cableLinkTypeFromOutput) == output);
        bool     to    = !output && (cable->key.moduleToIndex == module->key.index);

        if (  (from && (cable->key.connectorFromIoCount == connector))
           || (to && (cable->key.connectorToIoCount == connector))) {
            memset(cable, 0, sizeof(tCable));
            continue;
        }

        if (from && (cable->key.connectorFromIoCount > connector)) {
            cable->key.connectorFromIoCount--;
        }

        if (to && (cable->key.connectorToIoCount > connector)) {
            cable->key.connectorToIoCount--;
        }
    }
}

#define FORMAT_TABLE(t)    (t), (sizeof(t) / sizeof((t)[0]))

typedef void (*tFormatChange)(tModule * module, uint32_t v, const tFormatParam * row);

static void change_params(tModule * module, uint32_t variations, const tFormatParam * list, uint32_t count, tFormatChange change) {
    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t v = 0; (list[i].type == module->type) && (list[i].param < module->actualParamCount) && (v < variations); v++) {
            change(module, v, &list[i]);
        }
    }
}

static void change_invert(tModule * module, uint32_t v, const tFormatParam * row) {
    set_param_value(module, v, row->param, (module->param[v][row->param].value == 0u) ? 1u : 0u);
}

static void change_level(tModule * module, uint32_t v, const tFormatParam * row) {
    scale_param(module, v, row->param, law_level_from_15, 0);
}

static void change_mix_level(tModule * module, uint32_t v, const tFormatParam * row) {
    if (module->param[v][row->value].value != 1u) {
        scale_param(module, v, row->param, law_level_from_15, 0);
    }
}

static void change_limit(tModule * module, uint32_t v, const tFormatParam * row) {
    if (module->param[v][row->param].value > row->value) {
        set_param_value(module, v, row->param, row->value);
    }
}

// Formats 13 to 18, up to 19; `variations` is how many the file held
static void upgrade_module_to_19(uint32_t slot, tModule * module, uint32_t from, uint32_t variations) {
    tModuleType type = module->type;

    if (from < 14u) {
        if (type == moduleTypeFltPhase) {
            remove_param(slot, module, 9);
            remove_param(slot, module, 1);
            remove_param(slot, module, 0);
        }

        for (uint32_t i = 0; i < (sizeof(kAdded14) / sizeof(kAdded14[0])); i++) {
            if (kAdded14[i].type == type) {
                append_param(module, kAdded14[i].param, kAdded14[i].value);
            }
        }
    }

    if (from < 15u) {
        change_params(module, variations, FORMAT_TABLE(kInverted15), change_invert);
    }

    if (from < 16u) {
        change_params(module, variations, FORMAT_TABLE(kLevel16), change_level);
        change_params(module, variations, FORMAT_TABLE(kMixLevel16), change_mix_level);

        for (uint32_t v = 0; (type == moduleTypeFltLP) && (v < variations); v++) {
            set_param_value(module, v, 0, flthp_freq_from_19(module->param[v][0].value));
        }

        if (type == moduleTypeVocoder) {
            remove_param(slot, module, 16);
        } else if (type == moduleTypeDelayB) {
            remove_param(slot, module, 5);
            remove_connector(slot, module, 1, false);
        }
    }

    if (from < 17u) {
        if (type == moduleTypeGlide) {
            remove_param(slot, module, 2);
        }
        change_params(module, variations, FORMAT_TABLE(kLimited17), change_limit);

        // StChorus: half the Detune, its morphs with it, both rounded away from zero
        for (uint32_t v = 0; (type == moduleTypeStChorus) && (v < variations); v++) {
            tParam * p = &module->param[v][0];

            set_param_value(module, v, 0, (p->value + 1u) >> 1);

            for (uint32_t m = 0; m < NUM_MORPHS; m++) {
                int32_t delta = (int8_t)p->morphRange[m];

                if (delta != 0) {
                    p->morphRange[m] = (uint8_t)(int8_t)((delta + ((delta < 0) ? -1 : 1)) / 2);
                }
            }
        }

        // OscC and OscD: the last waveform moved to the third place
        if (((type == moduleTypeOscC) || (type == moduleTypeOscD)) && (module->mode[0].value > 1u)) {
            module->mode[0].value = (module->mode[0].value == 5u) ? 2u : (module->mode[0].value + 1u);
        }
    }

    if (from < 18u) {
        if (type == moduleTypeDigitizer) {
            remove_param(slot, module, 4);
            remove_param(slot, module, 3);
        } else if (type == moduleTypePitchTrack) {
            remove_param(slot, module, 0);
        }
    }

    // The outputs' Pad: +12 dB is gone, +6 dB is the most
    if ((from < 19u) && ((type == moduleType2toOut) || (type == moduleType4toOut)) && (module->actualParamCount > 2u)) {
        for (uint32_t v = 0; v < variations; v++) {
            tParam * p = &module->param[v][2];

            if (p->value <= 1u) {
                continue;
            }
            set_param_value(module, v, 2, 1);

            for (uint32_t m = 0; m < NUM_MORPHS; m++) {
                int32_t delta = (int8_t)p->morphRange[m];

                p->morphRange[m] = (uint8_t)(int8_t)((delta > 1) ? 1 : ((delta < -1) ? -1 : delta));
            }
        }
    }
}

// Modules rebuilt at format 21, and one type dropped at 22
static void upgrade_module_shape_to_22(uint32_t slot, tModule * module) {
    if (module->type == moduleTypeFreqShift) {
        remove_param(slot, module, 3);
        remove_param(slot, module, 1);
        append_param(module, 3, 1);
        remove_connector(slot, module, 4, true);
        remove_connector(slot, module, 3, true);
        remove_connector(slot, module, 0, true);
        remove_connector(slot, module, 2, false);
    } else if (module->type == moduleTypeRandomB) {
        remove_param(slot, module, 8);
    } else if (module->type == moduleTypeRndClkB) {
        remove_param(slot, module, 5);
        remove_param(slot, module, 1);
        remove_connector(slot, module, 3, false);

        if (module->mode[0].value > 1u) {
            module->mode[0].value = 1;
        }
    }
}

static void drop_module(uint32_t slot, const tModule * module) {
    for (uint32_t i = 0; i < MAX_NUM_CABLES; i++) {
        tCable * cable = get_cable_slot(slot, module->key.location, i);

        if (  (cable != NULL) && cable->active
           && ((cable->key.moduleFromIndex == module->key.index) || (cable->key.moduleToIndex == module->key.index))) {
            memset(cable, 0, sizeof(tCable));
        }
    }

    delete_module(module->key);
}

static void upgrade_module_from_19(uint32_t slot, tModule * module) {
    // notes §28 - Mix4-1S gained its Curve and Eq2Band its two Freqs, at their defaults. Only these: other types
    // keep the count they were saved with, as the G2 does (SeqNote and others hold fewer than our table lists)
    uint32_t full = module_param_count(module->type);

    if (((module->type == moduleTypeMix4to1S) || (module->type == moduleTypeEq2Band)) && (module->actualParamCount < full) && (full <= MAX_NUM_PARAMETERS)) {
        for (uint32_t v = 0; v < NUM_VARIATIONS_USB; v++) {
            for (uint32_t k = module->actualParamCount; k < full; k++) {
                set_param_value(module, v, k, module_param_default(module->type, k));
            }
        }

        module->actualParamCount = full;
    }

    for (uint32_t v = 0; v < NUM_VARIATIONS_USB; v++) {
        tParam * p = module->param[v];

        // these four dials' morphs keep their end point, trimmed to the dial, whether or not the value moves
        if (module->type == moduleTypeGlide) {
            scale_param(module, v, 0, (p[2].value == 1u) ? law_glide_from_21 : law_unchanged, 0);
        } else if (module->type == moduleTypeLfoA) {
            bool random = (p[4].value == 4u) || (p[4].value == 5u);

            scale_param(module, v, 0, random ? lfo_rate_from_19 : law_unchanged, p[7].value);
        } else if (module->type == moduleTypeLfoC) {
            // LfoC's Clk range keeps its value, where LfoA's does not
            bool random = ((module->mode[0].value == 4u) || (module->mode[0].value == 5u)) && (p[3].value < 4u);

            scale_param(module, v, 0, random ? lfo_rate_from_19 : law_unchanged, p[3].value);
        } else if (module->type == moduleTypeFltHP) {
            scale_param(module, v, 0, law_flt_freq_from_19, 0);
        }

        for (uint32_t k = 0; k < MAX_NUM_PARAMETERS; k++) {
            uint8_t * range = p[k].morphRange;

            if (param_listed(kDroppedMorph, sizeof(kDroppedMorph) / sizeof(kDroppedMorph[0]), module->type, k)) {
                memset(range, 0, NUM_MORPHS);
                continue;
            }
            uint8_t   fifth = range[4];   // the two groups at [4] and [5], as on the morph module

            range[4] = range[5];
            range[5] = fifth;
        }
    }

    (void)slot;
}

void protocol_upgrade_patch(uint32_t slot, uint32_t fileVersion) {
    if (slot >= MAX_SLOTS) {
        return;
    }

    if (fileVersion < FORMAT_MUTATION_LOCKS) {
        for (uint32_t l = 0; l < (uint32_t)locationMorph; l++) {
            for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
                tModule * module = get_module_slot(slot, l, i);

                if ((module != NULL) && module->active) {
                    module->excludeFromMutation = default_mutation_lock(module->type) ? 1u : 0u;
                }
            }
        }
    }

    if (fileVersion >= FORMAT_CURRENT_PARAMS) {
        return;
    }
    uint32_t variations = sParsedVariations[slot];

    if ((variations == 0u) || (variations > NUM_VARIATIONS_USB)) {
        variations = NUM_VARIATIONS;
    }

    for (uint32_t l = 0; l < (uint32_t)locationMorph; l++) {
        for (uint32_t i = 0; i < MAX_NUM_MODULES; i++) {
            tModule * module = get_module_slot(slot, l, i);

            if ((module == NULL) || !module->active) {
                continue;
            }

            if (module->type == moduleTypeUnknown77) {
                drop_module(slot, module);
                continue;
            }
            upgrade_module_to_19(slot, module, fileVersion, variations);
            upgrade_module_shape_to_22(slot, module);
            upgrade_module_from_19(slot, module);

            // a variation the file did not hold starts at the module's own settings
            for (uint32_t v = variations; v < NUM_VARIATIONS; v++) {
                for (uint32_t k = 0; k < module->actualParamCount; k++) {
                    set_param_value(module, v, k, module_param_default(module->type, k));
                }
            }
        }
    }

    // the patch's own Volume and its On/Off, by the same two changes
    tModule * volume = get_module_slot(slot, (uint32_t)locationMorph, (uint32_t)patchModuleVolume);

    for (uint32_t v = 0; (volume != NULL) && volume->active && (v < variations); v++) {
        if (fileVersion < 15u) {
            set_param_value(volume, v, 1, (volume->param[v][1].value == 0u) ? 1u : 0u);
        }

        if (fileVersion < 16u) {
            scale_param(volume, v, 0, law_level_from_15, 0);
        }
    }

    // the morph module: the groups at [4] and [5] swapped, the last group's source back to its first setting
    tModule * morph  = get_module_slot(slot, (uint32_t)locationMorph, (uint32_t)patchModuleMorph);

    if ((morph != NULL) && morph->active) {
        for (uint32_t v = 0; v < NUM_VARIATIONS_USB; v++) {
            uint8_t four   = morph->param[v][4].value;
            uint8_t source = morph->param[v][12].value;

            set_param_value(morph, v, 4, morph->param[v][5].value);
            set_param_value(morph, v, 5, four);
            set_param_value(morph, v, 12, morph->param[v][13].value);
            set_param_value(morph, v, 13, source);
            set_param_value(morph, v, 15, 0);
        }
    }

    for (uint32_t k = 0; k < MAX_NUM_KNOBS; k++) {
        tKnob *       knob   = &gKnobArray[slot].knob[k];

        if (  knob->assigned && (knob->location == (uint32_t)locationMorph)
           && (knob->moduleIndex == (uint32_t)patchModuleMorph) && (knob->isLed == 0u)) {
            knob->paramIndex = morph_param_from_19(knob->paramIndex);
        }
        tGlobalKnob * global = &gGlobalKnobArray[k];

        if (  global->assigned && (global->slotIndex == slot) && (global->location == (uint32_t)locationMorph)
           && (global->moduleIndex == (uint32_t)patchModuleMorph) && (global->isLed == 0u)) {
            global->paramIndex = morph_param_from_19(global->paramIndex);
        }
    }

    uint32_t kept = 0;

    for (uint32_t c = 0; c < gControllerCount[slot]; c++) {
        tController * ctrl   = &gControllerArray[slot].controller[c];
        tModule *     target = get_module_slot(slot, ctrl->location, ctrl->moduleIndex);

        if (  (target != NULL) && (ctrl->location < (uint32_t)locationMorph)
           && param_listed(kDroppedCtrl, sizeof(kDroppedCtrl) / sizeof(kDroppedCtrl[0]), target->type, ctrl->paramIndex)) {
            continue;
        }

        if ((ctrl->location == (uint32_t)locationMorph) && (ctrl->moduleIndex == (uint32_t)patchModuleMorph)) {
            ctrl->paramIndex = morph_param_from_19(ctrl->paramIndex);
        }
        gControllerArray[slot].controller[kept++] = *ctrl;
    }

    gControllerCount[slot] = kept;
}
