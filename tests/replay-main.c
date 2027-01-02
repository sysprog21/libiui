/*
 * replay: run a script on one port and record what it drew and reported
 *
 *   replay <adapter> <script> <out-dir>
 *   replay pack <script> <out-dir>
 *
 * The first writes <out-dir>/frames.rgba (every frame's RGBA bytes, in order)
 * and <out-dir>/actions.log (one line per frame). Exit status 0 on success, 1
 * on a failure, 2 when the port is not available here (nothing is written). The
 * second writes <out-dir>/script.bin, the script in the wire format of
 * replay-wire.h, for a target without a parser.
 */

#include <stdlib.h>
#include <string.h>
#if (defined(__linux__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__) && \
    (!defined(__linux__) || defined(__GLIBC__))
#include <execinfo.h>
#include <signal.h>
#include <unistd.h>
#define REPLAY_BACKTRACE 1
#endif

#include "common.h"
#include "replay.h"

#ifdef REPLAY_BACKTRACE
/* A crash in a run that sets IUI_REPLAY_BACKTRACE (scripts/check-parity.py
 * does) prints the frames of the stack to stderr, so that a failure on a
 * machine that cannot be reached shows where it happened
 */
static void on_crash(int sig)
{
    void *frames[32];
    /* Not async-signal-safe: should it block, the alarm ends the run */
    alarm(5);
    backtrace_symbols_fd(frames, backtrace(frames, 32), STDERR_FILENO);
    signal(sig, SIG_DFL);
    raise(sig);
}

static void install_crash_handler(void)
{
    if (!getenv("IUI_REPLAY_BACKTRACE"))
        return;
    /* The first call may allocate: do it before a signal arrives */
    void *warm[1];
    backtrace(warm, 1);
    signal(SIGSEGV, on_crash);
    signal(SIGBUS, on_crash);
    signal(SIGABRT, on_crash);
    signal(SIGILL, on_crash);
    signal(SIGFPE, on_crash);
}
#else
static void install_crash_handler(void) {}
#endif

static const replay_adapter *find_adapter(const char *name)
{
    const replay_adapter *list[] = {
#if defined(REPLAY_SDL2)
        replay_adapter_sdl2(),
#elif defined(REPLAY_WASM)
        replay_adapter_wasm(),
#else
        replay_adapter_headless(IUI_PIXEL_ARGB8888),
        replay_adapter_headless(IUI_PIXEL_RGB565),
#endif
    };
    for (size_t i = 0; i < sizeof(list) / sizeof(list[0]); i++)
        if (!strcmp(list[i]->name, name))
            return list[i];
    return NULL;
}

static int pack(const char *script_path, const char *out_dir)
{
    replay_script script;
    char err[128];
    if (!replay_script_load(script_path, &script, err, sizeof(err))) {
        fprintf(stderr, "replay: %s: %s\n", script_path, err);
        return 1;
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/script.bin", out_dir);
    FILE *out = fopen(path, "wb");
    bool ok = out && replay_script_pack(&script, out);
    ok = (out ? fclose(out) == 0 : false) && ok;
    replay_script_free(&script);
    if (!ok)
        fprintf(stderr, "replay: cannot write %s\n", path);
    return ok ? 0 : 1;
}

int main(int argc, char **argv)
{
    install_crash_handler();
    if (argc == 4 && !strcmp(argv[1], "pack"))
        return pack(argv[2], argv[3]);
    if (argc != 4) {
        fprintf(stderr, "usage: %s <adapter> <script> <out-dir>\n", argv[0]);
        return 1;
    }
    const replay_adapter *adapter = find_adapter(argv[1]);
    if (!adapter) {
        fprintf(stderr, "replay: no adapter '%s' in this build\n", argv[1]);
        return 1;
    }

    replay_script script;
    char err[128];
    if (!replay_script_load(argv[2], &script, err, sizeof(err))) {
        fprintf(stderr, "replay: %s: %s\n", argv[2], err);
        return 1;
    }

    char path[512];
    snprintf(path, sizeof(path), "%s/frames.rgba", argv[3]);
    FILE *frames = fopen(path, "wb");
    snprintf(path, sizeof(path), "%s/actions.log", argv[3]);
    FILE *log = fopen(path, "wb");
    if (!frames || !log) {
        fprintf(stderr, "replay: cannot write in %s\n", argv[3]);
        if (frames)
            fclose(frames);
        if (log)
            fclose(log);
        replay_script_free(&script);
        return 1;
    }

    replay_result res = {.frames = frames, .log = log};
    const char *reason = "";
    bool ok = replay_run(adapter, &script, &res, &reason);
    bool wrote = true;
    wrote &= fclose(frames) == 0;
    wrote &= fclose(log) == 0;
    replay_script_free(&script);
    if (!ok) {
        fprintf(stderr, "replay: %s: %s\n", adapter->name, reason);
        /* A port that cannot open is unavailable, a failed run is a failure */
        return res.unavailable ? 2 : 1;
    }
    if (!wrote) {
        fprintf(stderr, "replay: writing %s failed\n", argv[3]);
        return 1;
    }
    printf("%s: %u frames, pixels %016llx, log %016llx\n", adapter->name,
           res.frame_count, (unsigned long long) res.pixel_digest,
           (unsigned long long) res.log_digest);
    return 0;
}
