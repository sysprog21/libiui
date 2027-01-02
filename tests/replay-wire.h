/*
 * Replay wire format
 *
 * A script packed for a target that has no parser: the Cortex-M4 firmware
 * (ports/mcu-m4/replay.c) reads it through semihosting. `replay pack` writes it
 * (tests/replay-main.c), so the firmware runs what the script parser read.
 *
 * A file is a header record and one record per event, 12 bytes each, integers
 * little-endian:
 *
 *   header   "RPL1", event count (u32), 4 zero bytes
 *   event    type (u8, a replay_event_type), buttons (u8), modifiers (u8),
 *            0 (u8), x (i16), y (i16), arg (u32)
 *
 * MOVE and WHEEL carry x and y, MOVE_TO an offset in x and y and the target in
 * arg (the scene resolves it against the last frame, as a port does), PRESS and
 * RELEASE the buttons, KEY the modifiers and the key in arg, CHAR the code
 * point in arg, STEP its frame time in arg. A TEXT event is packed as one CHAR
 * event per code point, which is how every port queues it, so the firmware
 * needs no UTF-8 decoder.
 */

#ifndef TEST_REPLAY_WIRE_H
#define TEST_REPLAY_WIRE_H

#include <string.h>

#include "replay.h"

#define REPLAY_WIRE_SIZE 12u
#define REPLAY_WIRE_MAGIC "RPL1"

static inline void replay_wire_put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; i++)
        p[i] = (uint8_t) (v >> (8 * i));
}

static inline uint32_t replay_wire_get32(const uint8_t *p)
{
    return (uint32_t) p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 |
           (uint32_t) p[3] << 24;
}

static inline void replay_wire_header(uint8_t rec[REPLAY_WIRE_SIZE],
                                      uint32_t count)
{
    memset(rec, 0, REPLAY_WIRE_SIZE);
    memcpy(rec, REPLAY_WIRE_MAGIC, 4);
    replay_wire_put32(rec + 4, count);
}

/* The record of @a ev; a TEXT event is not one record (see above) */
static inline void replay_wire_encode(uint8_t rec[REPLAY_WIRE_SIZE],
                                      const replay_event *ev)
{
    int16_t x = (int16_t) ev->x, y = (int16_t) ev->y;
    rec[0] = (uint8_t) ev->type;
    rec[1] = ev->buttons;
    rec[2] = ev->modifiers;
    rec[3] = 0;
    rec[4] = (uint8_t) x;
    rec[5] = (uint8_t) ((uint16_t) x >> 8);
    rec[6] = (uint8_t) y;
    rec[7] = (uint8_t) ((uint16_t) y >> 8);
    replay_wire_put32(rec + 8, ev->type == REPLAY_STEP  ? ev->step_ms
                               : ev->type == REPLAY_KEY ? (uint32_t) ev->key
                               : ev->type == REPLAY_MOVE_TO
                                   ? (uint32_t) ev->target
                                   : ev->codepoint);
}

/* The event a packed record holds; text is not set (a TEXT is never packed) */
static inline void replay_wire_decode(const uint8_t rec[REPLAY_WIRE_SIZE],
                                      replay_event *ev)
{
    *ev = (replay_event) {
        .type = (replay_event_type) rec[0],
        .buttons = rec[1],
        .modifiers = rec[2],
        .x = (float) (int16_t) (rec[4] | rec[5] << 8),
        .y = (float) (int16_t) (rec[6] | rec[7] << 8),
    };
    uint32_t arg = replay_wire_get32(rec + 8);
    ev->key = (int) arg;
    ev->codepoint = arg;
    ev->step_ms = arg;
    ev->target = (int) arg;
}

#endif /* TEST_REPLAY_WIRE_H */
