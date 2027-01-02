/*
 * Replay Harness
 *
 * Script parser and frame loop. See replay.h and docs/replay.md.
 */

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "replay-wire.h"
#include "replay.h"

enum {
    REPLAY_MAX_EVENTS = 1 << 16,
    REPLAY_MAX_FILE = 1 << 20,
};

/* UTF-8 */

size_t replay_utf8_decode(const char *s, uint32_t *cp)
{
    const unsigned char *u = (const unsigned char *) s;
    size_t len;
    uint32_t v, min;

    if (u[0] < 0x80) {
        *cp = u[0];
        return u[0] ? 1 : 0;
    }
    if ((u[0] & 0xE0) == 0xC0) {
        len = 2, v = u[0] & 0x1F, min = 0x80;
    } else if ((u[0] & 0xF0) == 0xE0) {
        len = 3, v = u[0] & 0x0F, min = 0x800;
    } else if ((u[0] & 0xF8) == 0xF0) {
        len = 4, v = u[0] & 0x07, min = 0x10000;
    } else {
        return 0;
    }
    for (size_t i = 1; i < len; i++) {
        if ((u[i] & 0xC0) != 0x80)
            return 0; /* also a terminator: the sequence is cut short */
        v = v << 6 | (u[i] & 0x3F);
    }
    if (v < min || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF))
        return 0;
    *cp = v;
    return len;
}

size_t replay_utf8_encode(uint32_t cp, char *out)
{
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
        return 0;
    if (cp < 0x80) {
        out[0] = (char) cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char) (0xC0 | cp >> 6);
        out[1] = (char) (0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char) (0xE0 | cp >> 12);
        out[1] = (char) (0x80 | (cp >> 6 & 0x3F));
        out[2] = (char) (0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char) (0xF0 | cp >> 18);
    out[1] = (char) (0x80 | (cp >> 12 & 0x3F));
    out[2] = (char) (0x80 | (cp >> 6 & 0x3F));
    out[3] = (char) (0x80 | (cp & 0x3F));
    return 4;
}

/* Script parser */

static const struct {
    const char *name;
    int key;
} key_names[] = {
    {"backspace", IUI_KEY_BACKSPACE},
    {"tab", IUI_KEY_TAB},
    {"enter", IUI_KEY_ENTER},
    {"escape", IUI_KEY_ESCAPE},
    {"delete", IUI_KEY_DELETE},
    {"left", IUI_KEY_LEFT},
    {"right", IUI_KEY_RIGHT},
    {"up", IUI_KEY_UP},
    {"down", IUI_KEY_DOWN},
    {"home", IUI_KEY_HOME},
    {"end", IUI_KEY_END},
};

static const struct {
    const char *name;
    uint8_t bit;
} modifier_names[] = {
    {"ctrl", IUI_MOD_CTRL},
    {"shift", IUI_MOD_SHIFT},
    {"alt", IUI_MOD_ALT},
};

static const struct {
    const char *name;
    uint8_t bit;
} button_names[] = {
    {"left", IUI_MOUSE_LEFT},
    {"right", IUI_MOUSE_RIGHT},
    {"middle", IUI_MOUSE_MIDDLE},
};

static void fail(char *err, size_t size, unsigned line, const char *fmt, ...)
{
    if (!err || !size)
        return;
    int n = snprintf(err, size, "line %u: ", line);
    if (n < 0 || (size_t) n >= size)
        return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err + n, size - (size_t) n, fmt, ap);
    va_end(ap);
}

/* A decimal integer in [@lo, @hi] taking all of @tok */
static bool parse_int(const char *tok, long lo, long hi, long *out)
{
    char *end;
    errno = 0;
    long v = strtol(tok, &end, 10);
    if (end == tok || *end || errno || v < lo || v > hi)
        return false;
    *out = v;
    return true;
}

/* A code point: U+XXXX, 0xXXXX (hex) or decimal */
static bool parse_codepoint(const char *tok, uint32_t *out)
{
    char *end;
    int base = 10;
    if (!strncmp(tok, "U+", 2) || !strncmp(tok, "0x", 2))
        tok += 2, base = 16;
    if (!isxdigit((unsigned char) *tok))
        return false;
    errno = 0;
    unsigned long v = strtoul(tok, &end, base);
    char tmp[4];
    if (end == tok || *end || errno || v == 0 || v > 0x10FFFF ||
        !replay_utf8_encode((uint32_t) v, tmp))
        return false;
    *out = (uint32_t) v;
    return true;
}

static uint8_t parse_button(const char *tok)
{
    for (size_t i = 0; i < sizeof(button_names) / sizeof(button_names[0]); i++)
        if (!strcmp(tok, button_names[i].name))
            return button_names[i].bit;
    return 0;
}

/* Split @line in place on blanks; returns the token count */
static size_t split(char *line, char **tok, size_t max)
{
    size_t n = 0;
    char *p = line;
    while (*p) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            break;
        if (n == max)
            return max + 1;
        tok[n++] = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p)
            *p++ = '\0';
    }
    return n;
}

static bool parse_line(char *line,
                       unsigned lineno,
                       replay_event *ev,
                       bool *is_event,
                       char *err,
                       size_t err_size)
{
    char *hash = strchr(line, '#');
    if (hash)
        *hash = '\0';
    /* The text of a "text" event keeps its inner blanks: find it first */
    char *p = line;
    while (*p == ' ' || *p == '\t')
        p++;
    char *text = NULL;
    if (!strncmp(p, "text", 4) && (p[4] == ' ' || p[4] == '\t')) {
        text = p + 4;
        while (*text == ' ' || *text == '\t')
            text++;
        size_t n = strlen(text);
        while (n && (text[n - 1] == ' ' || text[n - 1] == '\t'))
            text[--n] = '\0';
        p[4] = '\0';
    }

    char *tok[8];
    size_t n = split(p, tok, 7);
    *is_event = false;
    if (n == 0)
        return true;
    if (n > 7) {
        fail(err, err_size, lineno, "too many words");
        return false;
    }

    *ev = (replay_event) {.line = lineno};
    const char *cmd = tok[0];
    long a, b;

    if (!strcmp(cmd, "move") && n >= 2 && tok[1][0] == '@') {
        int target = replay_scene_target(tok[1] + 1);
        if (target < 0) {
            fail(err, err_size, lineno, "unknown target '%s'", tok[1]);
            return false;
        }
        if (n != 4 || !parse_int(tok[2], -32768, 32767, &a) ||
            !parse_int(tok[3], -32768, 32767, &b)) {
            fail(err, err_size, lineno,
                 "move @NAME takes two integer offsets from its corner");
            return false;
        }
        ev->type = REPLAY_MOVE_TO;
        ev->target = target;
        ev->x = (float) a;
        ev->y = (float) b;
    } else if (!strcmp(cmd, "move")) {
        if (n != 3 || !parse_int(tok[1], -32768, 32767, &a) ||
            !parse_int(tok[2], -32768, 32767, &b)) {
            fail(err, err_size, lineno, "move takes two integer coordinates");
            return false;
        }
        ev->type = REPLAY_MOVE;
        ev->x = (float) a;
        ev->y = (float) b;
    } else if (!strcmp(cmd, "press") || !strcmp(cmd, "release")) {
        uint8_t button = n == 1   ? IUI_MOUSE_LEFT
                         : n == 2 ? parse_button(tok[1])
                                  : 0;
        if (!button) {
            fail(err, err_size, lineno, "%s takes left, right or middle", cmd);
            return false;
        }
        ev->type = cmd[0] == 'p' ? REPLAY_PRESS : REPLAY_RELEASE;
        ev->buttons = button;
    } else if (!strcmp(cmd, "key")) {
        ev->key = IUI_KEY_NONE;
        for (size_t i = 0;
             n >= 2 && i < sizeof(key_names) / sizeof(key_names[0]); i++)
            if (!strcmp(tok[1], key_names[i].name))
                ev->key = key_names[i].key;
        if (n < 2 || ev->key == IUI_KEY_NONE) {
            fail(err, err_size, lineno, "unknown key name");
            return false;
        }
        for (size_t i = 2; i < n; i++) {
            uint8_t bit = 0;
            for (size_t m = 0;
                 m < sizeof(modifier_names) / sizeof(modifier_names[0]); m++)
                if (!strcmp(tok[i], modifier_names[m].name))
                    bit = modifier_names[m].bit;
            if (!bit) {
                fail(err, err_size, lineno, "unknown modifier '%s'", tok[i]);
                return false;
            }
            ev->modifiers |= bit;
        }
        ev->type = REPLAY_KEY;
    } else if (!strcmp(cmd, "char")) {
        if (n != 2 || !parse_codepoint(tok[1], &ev->codepoint)) {
            fail(err, err_size, lineno, "char takes a code point (U+00E9)");
            return false;
        }
        ev->type = REPLAY_CHAR;
    } else if (!strcmp(cmd, "text")) {
        if (!text || !*text || strlen(text) >= sizeof(ev->text)) {
            fail(err, err_size, lineno,
                 "text takes a UTF-8 string of 1 to %zu bytes",
                 sizeof(ev->text) - 1);
            return false;
        }
        for (const char *s = text; *s;) {
            uint32_t cp;
            size_t len = replay_utf8_decode(s, &cp);
            if (!len || cp < 0x20 || cp == 0x7F) {
                fail(err, err_size, lineno,
                     "text is not valid UTF-8 without controls");
                return false;
            }
            s += len;
        }
        ev->type = REPLAY_TEXT;
        strcpy(ev->text, text);
    } else if (!strcmp(cmd, "wheel")) {
        if (n != 3 || !parse_int(tok[1], -1000, 1000, &a) ||
            !parse_int(tok[2], -1000, 1000, &b)) {
            fail(err, err_size, lineno, "wheel takes two integer step counts");
            return false;
        }
        ev->type = REPLAY_WHEEL;
        ev->x = (float) a;
        ev->y = (float) b;
    } else if (!strcmp(cmd, "step")) {
        a = REPLAY_DEFAULT_STEP_MS;
        if (n > 2 || (n == 2 && !parse_int(tok[1], 1, 1000, &a))) {
            fail(err, err_size, lineno,
                 "step takes a frame time of 1 to 1000 ms");
            return false;
        }
        ev->type = REPLAY_STEP;
        ev->step_ms = (unsigned) a;
    } else {
        fail(err, err_size, lineno, "unknown event '%s'", cmd);
        return false;
    }
    *is_event = true;
    return true;
}

bool replay_script_parse(const char *text,
                         replay_script *out,
                         char *err,
                         size_t err_size)
{
    out->events = NULL;
    out->count = 0;
    size_t cap = 0;
    unsigned lineno = 0;
    bool last_is_step = true; /* an empty script is not an error of its own */

    while (*text) {
        const char *eol = strchr(text, '\n');
        size_t len = eol ? (size_t) (eol - text) : strlen(text);
        char line[256];
        lineno++;
        if (len >= sizeof(line)) {
            fail(err, err_size, lineno, "line too long");
            goto bad;
        }
        memcpy(line, text, len);
        text += len + (eol ? 1 : 0); /* the whole line, CR included */
        if (len && line[len - 1] == '\r')
            len--; /* CRLF */
        line[len] = '\0';

        replay_event ev;
        bool is_event;
        if (!parse_line(line, lineno, &ev, &is_event, err, err_size))
            goto bad;
        if (!is_event)
            continue;
        if (out->count == cap) {
            if (cap >= REPLAY_MAX_EVENTS) {
                fail(err, err_size, lineno, "more than %d events",
                     REPLAY_MAX_EVENTS);
                goto bad;
            }
            cap = cap ? cap * 2 : 64;
            replay_event *grown = realloc(out->events, cap * sizeof(*grown));
            if (!grown) {
                fail(err, err_size, lineno, "out of memory");
                goto bad;
            }
            out->events = grown;
        }
        out->events[out->count++] = ev;
        last_is_step = ev.type == REPLAY_STEP;
    }
    if (!last_is_step) {
        fail(err, err_size, lineno, "events after the last step never run");
        goto bad;
    }
    return true;
bad:
    replay_script_free(out);
    return false;
}

bool replay_script_load(const char *path,
                        replay_script *out,
                        char *err,
                        size_t err_size)
{
    out->events = NULL;
    out->count = 0;
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(err, err_size, "cannot open %s", path);
        return false;
    }
    char *buf = malloc(REPLAY_MAX_FILE + 1);
    size_t len = buf ? fread(buf, 1, REPLAY_MAX_FILE + 1, f) : 0;
    bool read_ok = buf && !ferror(f);
    fclose(f);
    if (!read_ok || len > REPLAY_MAX_FILE) {
        free(buf);
        snprintf(err, err_size,
                 read_ok ? "%s is over %d bytes" : "cannot read %s", path,
                 REPLAY_MAX_FILE);
        return false;
    }
    buf[len] = '\0';
    if (strlen(buf) != len) {
        free(buf);
        snprintf(err, err_size, "%s holds a NUL byte", path);
        return false;
    }
    bool ok = replay_script_parse(buf, out, err, err_size);
    free(buf);
    return ok;
}

void replay_script_free(replay_script *script)
{
    free(script->events);
    script->events = NULL;
    script->count = 0;
}

/* The wire format */

static bool pack_event(FILE *out, const replay_event *ev)
{
    uint8_t rec[REPLAY_WIRE_SIZE];
    replay_wire_encode(rec, ev);
    return fwrite(rec, 1, sizeof(rec), out) == sizeof(rec);
}

/* Code points in a TEXT event, 0 for another event */
static size_t text_points(const replay_event *ev)
{
    size_t n = 0;
    for (const char *s = ev->type == REPLAY_TEXT ? ev->text : ""; *s; n++) {
        uint32_t cp;
        size_t len = replay_utf8_decode(s, &cp);
        if (!len)
            return 0;
        s += len;
    }
    return n;
}

bool replay_script_pack(const replay_script *script, FILE *out)
{
    size_t count = 0;
    for (size_t i = 0; i < script->count; i++)
        count += script->events[i].type == REPLAY_TEXT
                     ? text_points(&script->events[i])
                     : 1;
    uint8_t header[REPLAY_WIRE_SIZE];
    replay_wire_header(header, (uint32_t) count);
    if (fwrite(header, 1, sizeof(header), out) != sizeof(header))
        return false;

    for (size_t i = 0; i < script->count; i++) {
        replay_event ev = script->events[i];
        if (ev.type != REPLAY_TEXT) {
            if (!pack_event(out, &ev))
                return false;
            continue;
        }
        ev.type = REPLAY_CHAR;
        for (const char *s = script->events[i].text; *s;) {
            size_t len = replay_utf8_decode(s, &ev.codepoint);
            if (!len)
                return false; /* the parser rejects this; do not loop on it */
            s += len;
            if (!pack_event(out, &ev))
                return false;
        }
    }
    return true;
}

/* Frame loop */

#define FNV_BASIS 0xcbf29ce484222325ull
#define FNV_PRIME 0x100000001b3ull

static uint64_t fnv(uint64_t h, const void *data, size_t len)
{
    const unsigned char *p = data;
    while (len--)
        h = (h ^ *p++) * FNV_PRIME;
    return h;
}

bool replay_run(const replay_adapter *adapter,
                const replay_script *script,
                replay_result *res,
                const char **reason)
{
    const char *why = "the port could not be opened";
    bool ok = false;
    res->pixel_digest = res->log_digest = FNV_BASIS;
    res->frame_count = 0;
    res->unavailable = false;
    bool misuse = false;
    res->last_log[0] = '\0';

    iui_port_ctx *port = adapter->open(&why);
    if (!port) {
        *reason = why;
        res->unavailable = true;
        return false;
    }
    g_iui_port.configure(port);

    size_t buffer_size = iui_min_memory_size();
    void *buffer = malloc(buffer_size);
    uint8_t *rgba = malloc((size_t) REPLAY_WIDTH * REPLAY_HEIGHT * 4);
    iui_context *ui = NULL;
    if (buffer && rgba)
        ui = iui_init(&(iui_config_t) {
            .buffer = buffer,
            .buffer_size = buffer_size,
            .font_height = REPLAY_FONT_HEIGHT,
            .renderer = g_iui_port.get_renderer_callbacks(port),
            .vector = g_iui_port.get_vector_callbacks(port),
        });
    if (!ui) {
        *reason = "iui_init failed";
        goto out;
    }

    replay_scene_reset();
    for (size_t i = 0; i < script->count; i++) {
        const replay_event *ev = &script->events[i];
        if (ev->type != REPLAY_STEP) {
            replay_event resolved = *ev;
            if (!replay_scene_resolve(&resolved)) {
                *reason = "a target was not drawn in the last frame";
                goto out;
            }
            if (!adapter->send(port, &resolved)) {
                *reason = "an event could not be queued (input dropped)";
                goto out;
            }
            continue;
        }

        adapter->deliver(port);
        if (!g_iui_port.poll_events(port)) {
            *reason = "the port stopped";
            goto out;
        }
        iui_port_input input;
        g_iui_port.get_input(port, &input);
        iui_port_apply_input(ui, &input);

        /* The frame time is the script's: the port's own clock is not read */
        g_iui_port.begin_frame(port);
        iui_begin_frame(ui, (float) ev->step_ms / 1000.f);
        replay_scene_frame(ui);
        iui_end_frame(ui);
        char line[sizeof(res->last_log)];
        replay_scene_log(res->frame_count, line, sizeof(line));
        if (!test_frame_status_ok(ui, "replay frame"))
            misuse = true;
        g_iui_port.end_frame(port);

        uint8_t *px = rgba;
        for (int y = 0; y < REPLAY_HEIGHT; y++) {
            for (int x = 0; x < REPLAY_WIDTH; x++) {
                uint32_t argb = adapter->pixel(port, x, y);
                *px++ = (uint8_t) (argb >> 16);
                *px++ = (uint8_t) (argb >> 8);
                *px++ = (uint8_t) argb;
                *px++ = (uint8_t) (argb >> 24);
            }
        }
        size_t bytes = (size_t) REPLAY_WIDTH * REPLAY_HEIGHT * 4;
        res->pixel_digest = fnv(res->pixel_digest, rgba, bytes);
        res->log_digest = fnv(res->log_digest, line, strlen(line) + 1);
        if (res->frames && fwrite(rgba, 1, bytes, res->frames) != bytes) {
            *reason = "writing the frames failed";
            goto out;
        }
        if (res->log && fprintf(res->log, "%s\n", line) < 0) {
            *reason = "writing the log failed";
            goto out;
        }
        memcpy(res->last_log, line, sizeof(res->last_log));
        res->frame_count++;
    }
    ok = !misuse;
    if (!ok)
        *reason = "a frame misused the API";
out:
    free(rgba);
    free(buffer);
    adapter->close(port);
    return ok;
}
