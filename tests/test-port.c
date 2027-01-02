/*
 * Port Tests
 *
 * Regression tests for the headless port's shared memory interface and the
 * input helpers of port.h.
 */

#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#if defined(__APPLE__)
/* macOS hides mkdtemp() under strict POSIX */
#define _DARWIN_C_SOURCE
#endif
#include <dirent.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "common.h"
#include "headless-shm.h"
#include "headless.h"
#include "port-cmd.h"
#include "port-font.h"
#include "port-sw.h"
#include "port.h"

/* The benchmark scenes, as deterministic frames for the equality tests */
#include "bench-scenes.c"

#ifndef _WIN32
/* A per-process SHM name with @tag, with no object left under it */
static void port_shm_name(char *buf, size_t size, const char *tag)
{
    snprintf(buf, size, "/libiui_test_%s_%ld", tag, (long) getpid());
    shm_unlink(buf);
}

/* A 64x48 headless port with SHM enabled under the name port_shm_name() gives
 * for @tag, stored in @name.
 *
 * Returns NULL on failure.
 */
static iui_port_ctx *port_shm_open(char *name, size_t size, const char *tag)
{
    port_shm_name(name, size, tag);
    iui_port_ctx *port = g_iui_port.init(64, 48, "shm");
    if (port && !iui_headless_enable_shm(port, name)) {
        g_iui_port.shutdown(port);
        return NULL;
    }
    return port;
}

/* An object another party created first is not adopted, and the one created
 * instead is private to this user.
 */
static void test_shm_private_object(void)
{
    TEST(shm_private_object);
    char name[64];
    port_shm_name(name, sizeof(name), "own");

    /* Planted with open permissions before the backend starts */
    int planted = shm_open(name, O_CREAT | O_EXCL | O_RDWR, 0666);
    ASSERT_TRUE(planted >= 0);
    fchmod(planted, 0666);
    size_t size = iui_shm_total_size(64, 48);
    ASSERT_TRUE(ftruncate(planted, (off_t) size) == 0);
    uint32_t *view =
        mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, planted, 0);
    ASSERT_TRUE(view != MAP_FAILED);

    iui_port_ctx *port = g_iui_port.init(64, 48, "shm");
    ASSERT_NOT_NULL(port);
    bool enabled = iui_headless_enable_shm(port, name);
    uint32_t planted_magic = view[0];
    struct stat st = {0};
    int fd = shm_open(name, O_RDONLY, 0);
    bool private_mode = fd >= 0 && fstat(fd, &st) == 0 &&
                        (st.st_mode & 0777) == 0600 && st.st_uid == geteuid();
    if (fd >= 0)
        close(fd);
    iui_headless_disable_shm(port);
    g_iui_port.shutdown(port);
    munmap(view, size);
    close(planted);
    shm_unlink(name);

    ASSERT_TRUE(enabled);
    ASSERT_TRUE(planted_magic != IUI_SHM_MAGIC);
    ASSERT_TRUE(private_mode);

    /* Names other than '/' plus a plain name are refused */
    port = g_iui_port.init(64, 48, "shm");
    ASSERT_NOT_NULL(port);
    ASSERT_FALSE(iui_headless_enable_shm(port, ""));
    ASSERT_FALSE(iui_headless_enable_shm(port, "/"));
    ASSERT_FALSE(iui_headless_enable_shm(port, "noslash"));
    ASSERT_FALSE(iui_headless_enable_shm(port, "/a/b"));
    g_iui_port.shutdown(port);
    PASS();
}

/* A second host enabled under the name of a live one takes the name over;
 * shutting down the first then leaves the second's name in place.
 */
static void test_shm_second_host_keeps_name(void)
{
    TEST(shm_second_host_keeps_name);
    char name[64];
    iui_port_ctx *first = port_shm_open(name, sizeof(name), "two");
    ASSERT_NOT_NULL(first);
    iui_port_ctx *second = g_iui_port.init(64, 48, "shm");
    ASSERT_NOT_NULL(second);
    bool enabled = iui_headless_enable_shm(second, name);
    iui_headless_disable_shm(first);
    g_iui_port.shutdown(first);

    int fd = shm_open(name, O_RDONLY, 0);
    bool survives = fd >= 0;
    if (fd >= 0)
        close(fd);
    iui_headless_disable_shm(second);
    g_iui_port.shutdown(second);
    fd = shm_open(name, O_RDONLY, 0);
    bool removed = fd < 0;
    if (fd >= 0)
        close(fd);
    shm_unlink(name);

    ASSERT_TRUE(enabled);
    ASSERT_TRUE(survives);
    ASSERT_TRUE(removed);
    PASS();
}

/* Send screenshot command @file and return the response status */
static uint32_t port_shm_screenshot(iui_port_ctx *port, const char *file)
{
    iui_shm_header_t *hdr = iui_headless_get_shm_header(port);
    memset(hdr->command_path, 0, sizeof(hdr->command_path));
    snprintf(hdr->command_path, sizeof(hdr->command_path), "%s", file);
    hdr->command = IUI_SHM_CMD_SCREENSHOT;
    hdr->command_seq++;
    iui_headless_process_shm_commands(port);
    return hdr->response_status;
}

/* The peer names a screenshot file in the directory the host chose; it cannot
 * pick another path. The screenshot directory sits in a fresh one of the test's
 * own, so a path that escapes it lands where nothing else lives.
 */
static void test_shm_screenshot_confined(void)
{
    TEST(shm_screenshot_confined);
    char name[64], top[] = "/tmp/libiui_test_shotXXXXXX";
    ASSERT_NOT_NULL(mkdtemp(top));
    char dir[sizeof(top) + 16], outside[sizeof(top) + 32];
    char inside[sizeof(top) + 32];
    snprintf(dir, sizeof(dir), "%s/shots", top);
    snprintf(outside, sizeof(outside), "%s/../escape.png", dir);
    snprintf(inside, sizeof(inside), "%s/ok.png", dir);
    bool made = mkdir(dir, 0700) == 0;

    iui_port_ctx *port =
        made ? port_shm_open(name, sizeof(name), "shot") : NULL;
    uint32_t no_dir = IUI_SHM_STATUS_OK, absolute = IUI_SHM_STATUS_OK;
    uint32_t dotdot = IUI_SHM_STATUS_OK, parent = IUI_SHM_STATUS_OK;
    uint32_t plain = IUI_SHM_STATUS_ERROR;
    if (port) {
        /* No directory set: refused */
        no_dir = port_shm_screenshot(port, "ok.png");
        iui_headless_set_shm_screenshot_dir(port, dir);
        absolute = port_shm_screenshot(port, outside);
        dotdot = port_shm_screenshot(port, "../escape.png");
        parent = port_shm_screenshot(port, "..");
        plain = port_shm_screenshot(port, "ok.png");
        iui_headless_disable_shm(port);
        g_iui_port.shutdown(port);
    }

    /* Everything under @top was made by this test */
    bool saved = access(inside, F_OK) == 0;
    remove(inside);
    bool escaped = access(outside, F_OK) == 0;
    remove(outside);
    rmdir(dir);
    rmdir(top);

    ASSERT_TRUE(made);
    ASSERT_NOT_NULL(port);
    ASSERT_EQ(no_dir, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(absolute, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(dotdot, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(parent, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(plain, IUI_SHM_STATUS_OK);
    ASSERT_TRUE(saved);
    ASSERT_FALSE(escaped);
    PASS();
}

/* Count the entries of @dir other than . and .., or -1 if it cannot be read */
static int port_dir_entries(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d)
        return -1;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)))
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
            n++;
    closedir(d);
    return n;
}

/* A symlink or hard link planted under the requested name in the screenshot
 * directory is replaced, not written through: the file it leads to stays
 * untouched and the name holds a regular file of its own. A write that fails,
 * here onto a directory, leaves no temporary file behind either.
 */
static void test_shm_screenshot_no_links(void)
{
    TEST(shm_screenshot_no_links);
    char name[64], dir[] = "/tmp/libiui_test_linkXXXXXX";
    ASSERT_NOT_NULL(mkdtemp(dir));
    char target[sizeof(dir) + 16], sym[sizeof(dir) + 16];
    char hard[sizeof(dir) + 16], sub[sizeof(dir) + 16];
    snprintf(target, sizeof(target), "%s.target", dir);
    snprintf(sub, sizeof(sub), "%s/sub.png", dir);
    snprintf(sym, sizeof(sym), "%s/sym.png", dir);
    snprintf(hard, sizeof(hard), "%s/hard.png", dir);
    FILE *fp = fopen(target, "w");
    ASSERT_NOT_NULL(fp);
    fputs("keep", fp);
    fclose(fp);
    bool planted = symlink(target, sym) == 0 && link(target, hard) == 0 &&
                   mkdir(sub, 0700) == 0;

    iui_port_ctx *port = port_shm_open(name, sizeof(name), "link");
    uint32_t via_sym = IUI_SHM_STATUS_ERROR, via_hard = IUI_SHM_STATUS_ERROR;
    uint32_t onto_dir = IUI_SHM_STATUS_OK;
    if (port) {
        iui_headless_set_shm_screenshot_dir(port, dir);
        via_sym = port_shm_screenshot(port, "sym.png");
        via_hard = port_shm_screenshot(port, "hard.png");
        onto_dir = port_shm_screenshot(port, "sub.png");
        iui_headless_disable_shm(port);
        g_iui_port.shutdown(port);
    }

    struct stat st = {0}, st_sym = {0}, st_hard = {0};
    bool kept = stat(target, &st) == 0 && st.st_size == 4 && st.st_nlink == 1;
    bool sym_own = lstat(sym, &st_sym) == 0 && S_ISREG(st_sym.st_mode) &&
                   st_sym.st_size > 4;
    bool hard_own = lstat(hard, &st_hard) == 0 && S_ISREG(st_hard.st_mode) &&
                    st_hard.st_nlink == 1 && st_hard.st_size > 4;
    int entries = port_dir_entries(dir);
    remove(sym);
    remove(hard);
    rmdir(sub);
    remove(target);
    rmdir(dir);

    ASSERT_TRUE(planted);
    ASSERT_NOT_NULL(port);
    ASSERT_EQ(via_sym, IUI_SHM_STATUS_OK);
    ASSERT_EQ(via_hard, IUI_SHM_STATUS_OK);
    ASSERT_TRUE(kept);
    ASSERT_TRUE(sym_own);
    ASSERT_TRUE(hard_own);
    ASSERT_EQ(onto_dir, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(entries, 3);
    PASS();
}

/* Ring indices the peer sets far apart are not walked one by one */
static void test_shm_event_indices_bounded(void)
{
    TEST(shm_event_indices_bounded);
    char name[64];
    iui_port_ctx *port = port_shm_open(name, sizeof(name), "ring");
    ASSERT_NOT_NULL(port);
    iui_shm_header_t *hdr = iui_headless_get_shm_header(port);

    iui_shm_event_t *events = iui_shm_get_events(hdr);
    events[9 % IUI_SHM_EVENT_RING_SIZE] = (iui_shm_event_t) {
        .type = IUI_SHM_EVENT_MOUSE_MOVE, .x = 5.f, .y = 6.f};

    /* write = read - 1 claims about 4e9 pending events: all are dropped */
    hdr->event_read_idx = 10;
    hdr->event_write_idx = 9;
    iui_headless_process_shm_events(port);
    uint32_t read = hdr->event_read_idx;
    iui_port_input in = {0};
    g_iui_port.poll_events(port);
    g_iui_port.get_input(port, &in);
    float dropped_x = in.mouse_x;

    /* A sane batch is still taken whole */
    hdr->event_read_idx = 9;
    hdr->event_write_idx = 10;
    iui_headless_process_shm_events(port);
    uint32_t read2 = hdr->event_read_idx;
    g_iui_port.poll_events(port);
    g_iui_port.get_input(port, &in);
    float taken_x = in.mouse_x;

    iui_headless_disable_shm(port);
    g_iui_port.shutdown(port);
    ASSERT_EQ(read, 9u);
    ASSERT_NEAR(dropped_x, 0.f, 0.001f);
    ASSERT_EQ(read2, 10u);
    ASSERT_NEAR(taken_x, 5.f, 0.001f);
    PASS();
}

/* Keys and text sent in one SHM batch arrive one per frame in order, none lost;
 * scroll deltas add up.
 */
static void test_shm_input_queues(void)
{
    TEST(shm_input_queues);
    char name[64];
    iui_port_ctx *port = port_shm_open(name, sizeof(name), "keys");
    ASSERT_NOT_NULL(port);
    iui_shm_header_t *hdr = iui_headless_get_shm_header(port);
    iui_shm_event_t *events = iui_shm_get_events(hdr);
    const iui_shm_event_t batch[] = {
        {.type = IUI_SHM_EVENT_TEXT_INPUT, .text = 'a'},
        {.type = IUI_SHM_EVENT_TEXT_INPUT, .text = 'b'},
        {.type = IUI_SHM_EVENT_KEY_PRESS, .key = IUI_KEY_BACKSPACE},
        {.type = IUI_SHM_EVENT_TEXT_INPUT, .text = 'c'},
        {.type = IUI_SHM_EVENT_SCROLL, .y = 1.f},
        {.type = IUI_SHM_EVENT_SCROLL, .y = 2.f},
    };
    for (unsigned i = 0; i < 6; i++)
        events[i] = batch[i];
    hdr->event_write_idx = 6;

    /* The batch is read during the first poll and applies from the next */
    iui_port_input in;
    g_iui_port.poll_events(port);
    uint32_t text[4];
    int key[4];
    float scroll = 0.f;
    for (int f = 0; f < 4; f++) {
        g_iui_port.poll_events(port);
        g_iui_port.get_input(port, &in);
        text[f] = in.text;
        key[f] = in.key;
        scroll += in.scroll_y;
    }
    g_iui_port.poll_events(port);
    g_iui_port.get_input(port, &in);
    iui_headless_disable_shm(port);
    g_iui_port.shutdown(port);

    ASSERT_EQ(text[0], (uint32_t) 'a');
    ASSERT_EQ(text[1], (uint32_t) 'b');
    ASSERT_EQ(key[2], IUI_KEY_BACKSPACE);
    ASSERT_EQ(text[2], 0u);
    ASSERT_EQ(text[3], (uint32_t) 'c');
    ASSERT_EQ(in.text, 0u);
    ASSERT_EQ(in.key, IUI_KEY_NONE);
    ASSERT_NEAR(scroll, 3.f, 0.001f);
    PASS();
}

/* A click the peer sends after text arrives once the text has been handed out
 */
static void test_shm_click_after_text(void)
{
    TEST(shm_click_after_text);
    char name[64];
    iui_port_ctx *port = port_shm_open(name, sizeof(name), "order");
    ASSERT_NOT_NULL(port);
    iui_shm_header_t *hdr = iui_headless_get_shm_header(port);
    iui_shm_event_t *events = iui_shm_get_events(hdr);
    const iui_shm_event_t batch[] = {
        {.type = IUI_SHM_EVENT_TEXT_INPUT, .text = 'a'},
        {.type = IUI_SHM_EVENT_TEXT_INPUT, .text = 'b'},
        {.type = IUI_SHM_EVENT_MOUSE_CLICK, .x = 5.f, .y = 6.f, .key = 1},
    };
    for (unsigned i = 0; i < 3; i++)
        events[i] = batch[i];
    hdr->event_write_idx = 3;

    iui_port_input in;
    g_iui_port.poll_events(port);
    uint32_t text[3];
    uint8_t pressed[3];
    for (int f = 0; f < 3; f++) {
        g_iui_port.poll_events(port);
        g_iui_port.get_input(port, &in);
        text[f] = in.text;
        pressed[f] = in.mouse_pressed;
    }
    iui_headless_disable_shm(port);
    g_iui_port.shutdown(port);

    ASSERT_EQ(text[0], (uint32_t) 'a');
    ASSERT_EQ(text[1], (uint32_t) 'b');
    ASSERT_EQ(pressed[1], 0);
    ASSERT_EQ(pressed[2], IUI_MOUSE_LEFT);
    ASSERT_NEAR(in.press_x, 5.f, 0.001f);
    PASS();
}

/* Pointer coordinates the peer sends are finite and near the framebuffer: an
 * infinite or NaN one is dropped, a huge one clamped.
 */
static void test_shm_pointer_bounded(void)
{
    TEST(shm_pointer_bounded);
    char name[64];
    iui_port_ctx *port = port_shm_open(name, sizeof(name), "ptr");
    ASSERT_NOT_NULL(port);
    iui_shm_header_t *hdr = iui_headless_get_shm_header(port);
    iui_shm_event_t *events = iui_shm_get_events(hdr);
    const iui_shm_event_t batch[] = {
        {.type = IUI_SHM_EVENT_MOUSE_MOVE, .x = 10.f, .y = 20.f},
        {.type = IUI_SHM_EVENT_MOUSE_MOVE, .x = INFINITY, .y = 5.f},
        {.type = IUI_SHM_EVENT_MOUSE_DOWN, .x = NAN, .y = 5.f, .key = 1},
        {.type = IUI_SHM_EVENT_SCROLL, .y = -INFINITY},
    };
    for (unsigned i = 0; i < 4; i++)
        events[i] = batch[i];
    hdr->event_write_idx = 4;
    iui_port_input in = {0};
    g_iui_port.poll_events(port);
    g_iui_port.poll_events(port);
    g_iui_port.get_input(port, &in);
    float kept_x = in.mouse_x, kept_y = in.mouse_y, scroll = in.scroll_y;
    uint8_t pressed = in.mouse_pressed;

    events[4] = (iui_shm_event_t) {
        .type = IUI_SHM_EVENT_MOUSE_MOVE, .x = 1e30f, .y = -1e30f};
    hdr->event_write_idx = 5;
    g_iui_port.poll_events(port);
    g_iui_port.poll_events(port);
    g_iui_port.get_input(port, &in);
    iui_headless_disable_shm(port);
    g_iui_port.shutdown(port);

    ASSERT_NEAR(kept_x, 10.f, 0.001f);
    ASSERT_NEAR(kept_y, 20.f, 0.001f);
    ASSERT_NEAR(scroll, 0.f, 0.001f);
    ASSERT_EQ(pressed, 0);
    ASSERT_NEAR(in.mouse_x, 128.f, 0.001f);
    ASSERT_NEAR(in.mouse_y, -48.f, 0.001f);
    PASS();
}
#endif /* !_WIN32 */

/* The rasterizer clips far-off or NaN shapes before converting them to pixels:
 * a box spanning the framebuffer from far outside still fills it, and a NaN one
 * draws nothing.
 */
static void test_raster_far_coords(void)
{
    TEST(raster_far_coords);
    static uint32_t fb[16 * 16];
    memset(fb, 0, sizeof(fb));
    iui_raster_ctx_t r;
    iui_raster_init(&r, fb, 16, 16);
    iui_raster_rounded_rect(&r, NAN, 0.f, 16.f, 16.f, 0.f, 0xFF00FF00);
    iui_raster_rounded_rect(&r, 0.f, 0.f, 16.f, NAN, 4.f, 0xFF00FF00);
    iui_raster_circle_fill(&r, 8.f, 8.f, NAN, 0xFF00FF00);
    iui_raster_circle_stroke(&r, NAN, 8.f, 4.f, 1.f, 0xFF00FF00);
    uint32_t after_nan = fb[8 * 16 + 8];
    iui_raster_rounded_rect(&r, -1e30f, -1e30f, 2e30f, 2e30f, 4.f, 0xFF0000FF);
    uint32_t far_box = fb[8 * 16 + 8];
    iui_raster_capsule(&r, -1e30f, 4.f, 1e30f, 4.f, INFINITY, 0xFF0000FF);
    iui_raster_circle_fill(&r, 8.f, 8.f, 1e30f, 0xFF0000FF);
    iui_raster_arc(&r, 8.f, 8.f, 1e30f, 0.f, 1.f, 2.f, 0xFF0000FF);

    ASSERT_EQ(after_nan, 0u);
    ASSERT_EQ(far_box, 0xFF0000FFu);
    PASS();
}

/* Framebuffer layouts: a row holds its pixels, stays 4-byte aligned, and the
 * buffer size fits in size_t
 */
static void test_raster_layout_checked(void)
{
    TEST(raster_layout_checked);
    uint32_t fb[64];
    iui_raster_ctx_t r;
    memset(&r, 0, sizeof(r));

    ASSERT_TRUE(iui_raster_layout_valid(4, 4, 16));
    ASSERT_TRUE(iui_raster_layout_valid(4, 4, 20));
    ASSERT_TRUE(iui_raster_layout_valid(1, 1, 4));
    ASSERT_FALSE(iui_raster_layout_valid(0, 4, 16));
    ASSERT_FALSE(iui_raster_layout_valid(4, 0, 16));
    ASSERT_FALSE(iui_raster_layout_valid(-4, 4, 16));
    ASSERT_FALSE(iui_raster_layout_valid(4, -4, 16));
    ASSERT_FALSE(iui_raster_layout_valid(4, 4, 12)); /* stride < width * 4 */
    ASSERT_FALSE(iui_raster_layout_valid(4, 4, 0));
    ASSERT_FALSE(iui_raster_layout_valid(4, 4, 17)); /* not a multiple of 4 */
    ASSERT_FALSE(iui_raster_layout_valid(4, 4, 18));
    ASSERT_FALSE(iui_raster_layout_valid(4, 4, 19));
    ASSERT_FALSE(iui_raster_layout_valid(4, 4, SIZE_MAX & ~(size_t) 3));
    ASSERT_FALSE(iui_raster_layout_valid(4, 2, SIZE_MAX / 2 + 1));
    ASSERT_TRUE(iui_raster_layout_valid(4, 1, SIZE_MAX & ~(size_t) 3));

    /* A rejected layout leaves the context as it was */
    ASSERT_FALSE(iui_raster_setup(&r, fb, 4, 4, 12));
    ASSERT_FALSE(iui_raster_setup(&r, fb, 0, 4, 0));
    ASSERT_FALSE(iui_raster_setup(&r, NULL, 4, 4, 16));
    ASSERT_NULL(r.framebuffer);
    ASSERT_EQ(r.width, 0);

    /* Stride 0 means packed rows */
    ASSERT_TRUE(iui_raster_setup(&r, fb, 5, 3, 0));
    ASSERT_EQ(r.stride_bytes, 20u);
    ASSERT_TRUE(iui_raster_setup(&r, fb, 5, 3, 32));
    ASSERT_EQ(r.stride_bytes, 32u);
    ASSERT_TRUE(iui_raster_row(&r, 2) == fb + 16);

    ASSERT_NULL(iui_headless_init_stride(8, 8, 28));
    ASSERT_NULL(iui_headless_init_stride(8, 8, 30));
    ASSERT_NULL(iui_headless_init_stride(8, 8, SIZE_MAX & ~(size_t) 3));
    iui_port_ctx *port = iui_headless_init_stride(8, 8, 0);
    ASSERT_NOT_NULL(port);
    ASSERT_EQ(iui_headless_get_framebuffer_stride(port), 32u);
    g_iui_port.shutdown(port);
    PASS();
}

#define STRIDE_GUARD 64 /* bytes of canary before and after the buffer */
#define STRIDE_CANARY 0xA5u

/* Draw every primitive, some past the edges, into a framebuffer of @a w by
 * @a h pixels with rows @a stride_bytes apart inside a canary-filled buffer.
 * Copies the packed pixels to @a out and returns 0 if no byte outside the
 * pixels of a row changed.
 */
static int stride_draw(int w, int h, size_t stride_bytes, uint32_t *out)
{
    size_t total = stride_bytes * (size_t) h;
    uint8_t *mem = malloc(total + 2 * STRIDE_GUARD);
    if (!mem)
        return 1;
    memset(mem, STRIDE_CANARY, total + 2 * STRIDE_GUARD);
    uint32_t *fb = (uint32_t *) (void *) (mem + STRIDE_GUARD);

    iui_raster_ctx_t r;
    int bad = !iui_raster_setup(&r, fb, w, h, stride_bytes);
    if (!bad) {
        const float fw = (float) w, fh = (float) h;
        iui_raster_clear(&r, 0xFF102030);
        iui_raster_fill_rect(&r, -3, -3, w + 6, 2, 0xFFFF0000);
        iui_raster_fill_rect(&r, 1, 1, w - 2, h - 2, 0x80FFFFFF);
        iui_raster_hline(&r, -5, w + 5, h - 1, 0xFF00FF00);
        iui_raster_hline(&r, w - 1, -5, 0, 0x8000FF00);
        iui_raster_hline(&r, 0, w, h, 0xFFFFFFFF);
        iui_raster_hline(&r, 0, w, -1, 0xFFFFFFFF);
        iui_raster_pixel(&r, 0, 0, 0xFFFFFFFF);
        iui_raster_pixel(&r, w - 1, h - 1, 0x80FF00FF);
        iui_raster_pixel(&r, w, h - 1, 0xFFFFFFFF);
        iui_raster_pixel(&r, w - 1, h, 0xFFFFFFFF);
        iui_raster_pixel(&r, -1, 0, 0xFFFFFFFF);
        iui_raster_pixel_aa(&r, w - 1, 0, 0xFF0000FF, 0.5f);
        iui_raster_rounded_rect(&r, -4.f, -4.f, fw + 8.f, fh + 8.f, 6.f,
                                0x400000FF);
        iui_raster_capsule(&r, -5.f, -5.f, fw + 5.f, fh + 5.f, 2.f, 0xFFFFFF00);
        iui_raster_line(&r, fw, 0.f, 0.f, fh, 1.5f, 0xC0FF00FF);
        iui_raster_circle_fill(&r, fw - 1.f, fh - 1.f, 7.f, 0xC000FFFF);
        iui_raster_circle_stroke(&r, 1.f, 1.f, 6.f, 2.f, 0xFFFFFFFF);
        iui_raster_arc(&r, fw / 2.f, fh / 2.f, fw, 0.f, 4.f, 3.f, 0xFF808080);
        iui_raster_set_clip(&r, 2, 2, w - 2, h - 2);
        iui_raster_fill_rect(&r, 0, 0, w, h, 0x80FF8000);
        iui_raster_reset_clip(&r);
        iui_raster_clear(&r, 0xFF102030);
        iui_raster_circle_fill(&r, fw / 2.f, fh / 2.f, fh, 0xFF204060);
    }

    for (size_t i = 0; i < STRIDE_GUARD; i++)
        if (mem[i] != STRIDE_CANARY ||
            mem[STRIDE_GUARD + total + i] != STRIDE_CANARY)
            bad = 1;
    for (int y = 0; y < h; y++) {
        const uint8_t *row = mem + STRIDE_GUARD + (size_t) y * stride_bytes;
        for (size_t i = (size_t) w * 4; i < stride_bytes; i++)
            if (row[i] != STRIDE_CANARY)
                bad = 1;
        memcpy(out + (size_t) y * (size_t) w, row, (size_t) w * 4);
    }
    free(mem);
    return bad;
}

/* Odd widths and heights, strides past the width, single pixel rows and
 * columns: the pixels equal the packed ones and nothing else is written
 */
static void test_raster_stride_guarded(void)
{
    TEST(raster_stride_guarded);
    static const int dims[][2] = {{1, 1},   {1, 9},   {9, 1}, {7, 5},
                                  {13, 11}, {32, 17}, {31, 3}};
    static const size_t extra[] = {0, 4, 8, 12, 36, 132};
    for (size_t d = 0; d < sizeof(dims) / sizeof(dims[0]); d++) {
        int w = dims[d][0], h = dims[d][1];
        uint32_t *ref = malloc((size_t) w * (size_t) h * 4);
        uint32_t *got = malloc((size_t) w * (size_t) h * 4);
        ASSERT_NOT_NULL(ref);
        ASSERT_NOT_NULL(got);
        ASSERT_EQ(stride_draw(w, h, (size_t) w * 4, ref), 0);
        for (size_t e = 0; e < sizeof(extra) / sizeof(extra[0]); e++) {
            ASSERT_EQ(stride_draw(w, h, (size_t) w * 4 + extra[e], got), 0);
            ASSERT_EQ(memcmp(ref, got, (size_t) w * (size_t) h * 4), 0);
        }
        free(ref);
        free(got);
    }
    PASS();
}

/* A strided surface of the headless port exports the pixels a packed one does
 * and leaves the padding of its rows alone
 */
static void test_headless_stride_export(void)
{
    TEST(headless_stride_export);
    enum { W = 21, H = 9, STRIDE = W * 4 + 20 };
    iui_port_ctx *packed = iui_headless_init_stride(W, H, 0);
    iui_port_ctx *strided = iui_headless_init_stride(W, H, STRIDE);
    ASSERT_NOT_NULL(packed);
    ASSERT_NOT_NULL(strided);
    ASSERT_EQ(iui_headless_get_framebuffer_stride(strided), (size_t) STRIDE);

    uint8_t *raw =
        (uint8_t *) (uintptr_t) iui_headless_get_framebuffer(strided);
    for (size_t i = 0; i < (size_t) STRIDE * H; i++)
        raw[i] = STRIDE_CANARY;

    iui_port_ctx *ports[2] = {packed, strided};
    for (int i = 0; i < 2; i++) {
        g_iui_port.configure(ports[i]);
        g_iui_port.begin_frame(ports[i]);
        iui_renderer_t ops = g_iui_port.get_renderer_callbacks(ports[i]);
        ops.draw_box((iui_rect_t) {-2, -2, W + 4, 5}, 3.f, 0xFF3366CC,
                     ops.user);
        ops.draw_box((iui_rect_t) {4, 3, W, H}, 2.f, 0x80FFFFFF, ops.user);
        g_iui_port.end_frame(ports[i]);
    }

    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++)
            ASSERT_EQ(iui_headless_get_pixel(strided, x, y),
                      iui_headless_get_pixel(packed, x, y));
        for (size_t i = (size_t) W * 4; i < (size_t) STRIDE; i++)
            ASSERT_EQ(raw[(size_t) y * STRIDE + i], STRIDE_CANARY);
    }
    ASSERT_EQ(iui_headless_get_pixel(strided, W, 0), 0u);
    ASSERT_EQ(iui_headless_get_pixel(strided, 0, H), 0u);

    /* The PNGs hold packed rows: the same bytes */
    bool same = true;
#ifndef _WIN32
    char top[] = "/tmp/libiui_test_strideXXXXXX";
    same = mkdtemp(top) != NULL;
    char a[sizeof(top) + 16], b[sizeof(top) + 16];
    snprintf(a, sizeof(a), "%s/a.png", top);
    snprintf(b, sizeof(b), "%s/b.png", top);
    if (same)
        same = iui_headless_save_screenshot(packed, a) &&
               iui_headless_save_screenshot(strided, b);
    FILE *fa = same ? fopen(a, "rb") : NULL, *fb = same ? fopen(b, "rb") : NULL;
    same = same && fa && fb;
    while (same) {
        int ca = fgetc(fa), cb = fgetc(fb);
        if (ca != cb)
            same = false;
        if (ca == EOF || cb == EOF)
            break;
    }
    if (fa)
        fclose(fa);
    if (fb)
        fclose(fb);
    remove(a);
    remove(b);
    rmdir(top);
#endif
    g_iui_port.shutdown(packed);
    g_iui_port.shutdown(strided);
    ASSERT_TRUE(same);
    PASS();
}

/* The port key queue keeps order and drops only on overflow */
static void test_port_key_queue(void)
{
    TEST(port_key_queue);
    static iui_port_key_queue q;
    memset(&q, 0, sizeof(q));
    for (unsigned i = 0; i < IUI_PORT_KEY_QUEUE_SIZE; i++)
        ASSERT_TRUE(iui_port_key_queue_push(&q, IUI_KEY_NONE, 0, 'a' + i % 26));
    ASSERT_FALSE(iui_port_key_queue_push(&q, IUI_KEY_ENTER, 0, 0));
    ASSERT_FALSE(iui_port_key_queue_push(&q, IUI_KEY_NONE, 0, 0));

    iui_port_input in = {0};
    for (unsigned i = 0; i < IUI_PORT_KEY_QUEUE_SIZE; i++) {
        /* Nothing is taken while the frame already holds input */
        iui_port_key_queue_pop(&q, &in);
        ASSERT_EQ(in.text, (uint32_t) ('a' + i % 26));
        iui_port_key_queue_pop(&q, &in);
        ASSERT_EQ(q.count, IUI_PORT_KEY_QUEUE_SIZE - i - 1);
        iui_port_reset_input(&in);
    }
    ASSERT_TRUE(iui_port_key_queue_push(&q, IUI_KEY_TAB, IUI_MOD_SHIFT, 0));
    iui_port_key_queue_pop(&q, &in);
    ASSERT_EQ(in.key, IUI_KEY_TAB);
    ASSERT_EQ(in.modifiers, IUI_MOD_SHIFT);
    PASS();
}

/* Queued edges of other buttons leave the left button's press and release
 * positions alone, and a release filled in by hand lands at the pointer.
 */
static void test_port_left_edge_positions(void)
{
    TEST(port_left_edge_positions);
    void *buffer = malloc(iui_min_memory_size());
    iui_context *ctx = create_test_context(buffer, false);
    ASSERT_NOT_NULL(ctx);

    /* Left down over A, right down over B */
    iui_port_input in = {0};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, true, 10.f, 10.f);
    iui_port_queue_button(&in, IUI_MOUSE_RIGHT, true, 90.f, 90.f);
    in.mouse_x = in.mouse_y = 90.f;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    iui_vec2 press = ctx->left_press_pos;
    iui_end_frame(ctx);

    /* Left up over A, right up over B */
    in = (iui_port_input) {.mouse_x = 90.f, .mouse_y = 90.f};
    iui_port_queue_button(&in, IUI_MOUSE_LEFT, false, 20.f, 20.f);
    iui_port_queue_button(&in, IUI_MOUSE_RIGHT, false, 90.f, 90.f);
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    iui_vec2 release = ctx->left_release_pos;
    iui_end_frame(ctx);

    /* A press and a release filled in by hand */
    in = (iui_port_input) {.mouse_x = 30.f, .mouse_y = 30.f};
    in.mouse_pressed = IUI_MOUSE_LEFT;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    iui_end_frame(ctx);
    in = (iui_port_input) {.mouse_x = 70.f, .mouse_y = 60.f};
    in.mouse_released = IUI_MOUSE_LEFT;
    iui_port_apply_input(ctx, &in);
    iui_begin_frame(ctx, 0.016f);
    iui_vec2 by_hand = ctx->left_release_pos;
    iui_end_frame(ctx);
    free(buffer);

    ASSERT_NEAR(press.x, 10.f, 0.01f);
    ASSERT_NEAR(release.x, 20.f, 0.01f);
    ASSERT_NEAR(by_hand.x, 70.f, 0.01f);
    ASSERT_NEAR(by_hand.y, 60.f, 0.01f);
    PASS();
}

/* A left press queued after text waits until that text has been handed out: the
 * last of it comes a frame ahead of the press, and text typed after the press
 * is not held back.
 */
static void test_port_press_after_text(void)
{
    TEST(port_press_after_text);
    static iui_port_key_queue keys;
    memset(&keys, 0, sizeof(keys));
    iui_port_input queued = {0}, frame;
    iui_port_key_queue_push(&keys, IUI_KEY_NONE, 0, 'a');
    iui_port_key_queue_push(&keys, IUI_KEY_NONE, 0, 'b');
    queued.mouse_x = queued.mouse_y = 40.f;
    iui_port_queue_button_after(&queued, &keys, IUI_MOUSE_LEFT, true, 40.f,
                                40.f);
    iui_port_queue_button_after(&queued, &keys, IUI_MOUSE_LEFT, false, 40.f,
                                40.f);
    iui_port_key_queue_push(&keys, IUI_KEY_NONE, 0, 'c');

    uint32_t text[4];
    uint8_t pressed[4], released[4];
    for (int f = 0; f < 4; f++) {
        iui_port_take_frame_input(&frame, &queued, &keys);
        text[f] = frame.text;
        pressed[f] = frame.mouse_pressed;
        released[f] = frame.mouse_released;
    }
    ASSERT_EQ(text[0], (uint32_t) 'a');
    ASSERT_EQ(pressed[0], 0);
    ASSERT_EQ(text[1], (uint32_t) 'b');
    ASSERT_EQ(pressed[1], 0);
    ASSERT_EQ(released[1], 0);
    ASSERT_EQ(pressed[2], IUI_MOUSE_LEFT);
    ASSERT_EQ(released[2], IUI_MOUSE_LEFT);
    ASSERT_EQ(text[2], (uint32_t) 'c');
    ASSERT_EQ(pressed[3], 0);
    ASSERT_NEAR(frame.mouse_x, 40.f, 0.001f);

    /* With nothing queued ahead, the press is handed out at once */
    iui_port_queue_button_after(&queued, &keys, IUI_MOUSE_LEFT, true, 5.f, 5.f);
    iui_port_take_frame_input(&frame, &queued, &keys);
    ASSERT_EQ(frame.mouse_pressed, IUI_MOUSE_LEFT);
    PASS();
}

/* Path points dropped at IUI_PORT_MAX_PATH_POINTS set a flag that survives the
 * reset after a stroke and is taken exactly once
 */
static void test_path_overflow_flag(void)
{
    TEST(path_overflow_flag);
    iui_path_state_t path;
    memset(&path, 0, sizeof(path));
    iui_path_init(&path);

    iui_path_move_to(&path, 0.f, 0.f);
    for (int i = 1; i < IUI_PORT_MAX_PATH_POINTS; i++)
        iui_path_line_to(&path, (float) i, 0.f);
    ASSERT_EQ(path.count, IUI_PORT_MAX_PATH_POINTS);
    ASSERT_FALSE(iui_path_take_overflow(&path)); /* exactly full: no drop */

    iui_path_line_to(&path, 1000.f, 0.f);
    ASSERT_EQ(path.count, IUI_PORT_MAX_PATH_POINTS);
    iui_path_reset(&path); /* what a stroke does before the core polls */
    ASSERT_TRUE(iui_path_take_overflow(&path));
    ASSERT_FALSE(iui_path_take_overflow(&path));

    /* Curve tessellation and the scaled variants drop points the same way */
    iui_path_move_to(&path, 0.f, 0.f);
    for (int i = 1; i < IUI_PORT_MAX_PATH_POINTS; i++)
        iui_path_line_to(&path, (float) i, 0.f);
    iui_path_curve_to(&path, 10.f, 0.f, 20.f, 10.f, 30.f, 0.f);
    ASSERT_TRUE(iui_path_take_overflow(&path));
    iui_path_curve_to_scaled(&path, 10.f, 0.f, 20.f, 10.f, 30.f, 0.f, 2.f);
    ASSERT_TRUE(iui_path_take_overflow(&path));
    iui_path_line_to_scaled(&path, 1.f, 1.f, 2.f);
    ASSERT_TRUE(iui_path_take_overflow(&path));

    /* A new subpath has room again */
    iui_path_move_to(&path, 0.f, 0.f);
    ASSERT_FALSE(iui_path_take_overflow(&path));
    PASS();
}

/* The port under test; flood_stroke() adds too many points to its path, as a
 * glyph longer than the buffer would, before the real stroke
 */
static const iui_vector_t *g_flood_real;
static bool g_flood_on;

static void flood_stroke(float width, uint32_t color, void *user)
{
    if (g_flood_on) {
        g_flood_real->path_move(0.f, 0.f, user);
        for (int i = 0; i <= IUI_PORT_MAX_PATH_POINTS; i++)
            g_flood_real->path_line((float) i, 1.f, user);
    }
    g_flood_real->path_stroke(width, color, user);
}

/* Through a port's own vector callbacks, the overflow reaches the core status
 * and is gone the next frame.
 */
static void flood_and_check(iui_port_ctx *port, const char *name)
{
    TEST(path_overflow_reaches_status);
    ASSERT_NOT_NULL(port);
    g_iui_port.configure(port);
    const iui_vector_t *real = g_iui_port.get_vector_callbacks(port);
    ASSERT_NOT_NULL(real);
    ASSERT_NOT_NULL(real->path_overflowed);

    g_flood_real = real;
    g_flood_on = true;
    iui_vector_t flood = *real;
    flood.path_stroke = flood_stroke;

    void *buffer = malloc(iui_min_memory_size());
    ASSERT_NOT_NULL(buffer);
    iui_context *ui = iui_init(&(iui_config_t) {
        .buffer = buffer,
        .buffer_size = iui_min_memory_size(),
        .font_height = 16.f,
        .renderer = g_iui_port.get_renderer_callbacks(port),
        .vector = &flood,
    });
    if (!ui) {
        free(buffer);
        FAIL("iui_init failed");
        return;
    }

    iui_begin_frame(ui, 1.f / 60.f);
    ASSERT_TRUE(iui_begin_window(ui, name, 0, 0, 64, 48, 0));
    iui_text(ui, IUI_ALIGN_LEFT, "A");
    iui_end_window(ui);
    iui_end_frame(ui);
    ASSERT_EQ(iui_get_status(ui), IUI_ERR_CAPACITY);
    ASSERT_EQ(iui_get_status_detail(ui), IUI_DETAIL_PATH_POINTS);

    /* The flag was taken: normal text in the next frame reports nothing */
    g_flood_on = false;
    iui_begin_frame(ui, 1.f / 60.f);
    ASSERT_TRUE(iui_begin_window(ui, name, 0, 0, 64, 48, 0));
    iui_end_window(ui);
    iui_end_frame(ui);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    free(buffer);
    PASS();
}

static void test_path_overflow_reaches_status(void)
{
    iui_port_ctx *port = g_iui_port.init(64, 48, "path overflow");
    flood_and_check(port, "Headless");
    if (port)
        g_iui_port.shutdown(port);
}

/* The surface that sdl2.c and wasm.c bind has its own path buffer */
static void test_sw_surface_path_overflow(void)
{
    TEST(sw_surface_path_overflow);
    iui_sw_surface_t surface;
    memset(&surface, 0, sizeof(surface));
    ASSERT_TRUE(iui_sw_surface_resize(&surface, 64, 48, 1.f));
    iui_renderer_t render;
    iui_vector_t vector;
    memset(&vector, 0, sizeof(vector));
    iui_sw_surface_bind(&surface, &render, &vector);
    ASSERT_NOT_NULL(vector.path_overflowed);

    vector.path_move(0.f, 0.f, render.user);
    for (int i = 0; i < IUI_PORT_MAX_PATH_POINTS; i++)
        vector.path_line((float) (i % 60), 1.f, render.user);
    vector.path_stroke(1.f, 0xffffffffu, render.user);
    ASSERT_TRUE(vector.path_overflowed(render.user));
    ASSERT_FALSE(vector.path_overflowed(render.user));

    vector.path_move(0.f, 0.f, render.user);
#if IUI_PORT_MAX_PATH_POINTS >= 2
    vector.path_line(5.f, 5.f, render.user);
#endif
    vector.path_stroke(1.f, 0xffffffffu, render.user);
    ASSERT_FALSE(vector.path_overflowed(render.user));
    iui_sw_surface_free(&surface);
    PASS();
}

/* A presenting surface pads its rows and can hold RGB565: the pitch and the
 * format tell an upload where each pixel is
 */
static void test_sw_surface_pitch_format(void)
{
    TEST(sw_surface_pitch_format);
    iui_sw_surface_t surface;
    memset(&surface, 0, sizeof(surface));
    ASSERT_EQ(iui_sw_surface_pitch(&surface), 0);
    ASSERT_TRUE(iui_sw_surface_format(&surface) == IUI_PIXEL_ARGB8888);

    /* 3 pixels of 2 bytes are 6; rows start 8 bytes apart */
    ASSERT_TRUE(
        iui_sw_surface_resize_format(&surface, 3, 2, 1.f, IUI_PIXEL_RGB565));
    ASSERT_EQ(iui_sw_surface_pitch(&surface), 8);
    ASSERT_TRUE(iui_sw_surface_format(&surface) == IUI_PIXEL_RGB565);
    iui_sw_surface_begin(&surface, 0xFF0000FF);
    const uint8_t *bytes = (const uint8_t *) surface.pixels;
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 3; x++) {
            uint16_t p;
            memcpy(&p, bytes + (size_t) y * 8 + (size_t) x * 2, sizeof(p));
            ASSERT_EQ(p, iui_rgb565_encode(0xFF0000FF));
        }
        /* The padding is not drawn on */
        ASSERT_EQ(bytes[(size_t) y * 8 + 6], 0);
        ASSERT_EQ(bytes[(size_t) y * 8 + 7], 0);
    }

    /* Another format replaces the pixels; a bad size changes nothing */
    ASSERT_TRUE(iui_sw_surface_resize(&surface, 3, 2, 1.f));
    ASSERT_TRUE(iui_sw_surface_format(&surface) == IUI_PIXEL_ARGB8888);
    ASSERT_EQ(iui_sw_surface_pitch(&surface), 12);
    ASSERT_FALSE(iui_sw_surface_resize(&surface, 0, 2, 1.f));
    ASSERT_EQ(surface.width, 3);
    ASSERT_EQ(iui_sw_surface_pitch(&surface), 12);
    iui_sw_surface_free(&surface);
    PASS();
}

/* Command buffer (ports/port-cmd.h) */

/* A renderer that folds every call into a hash, to compare two call streams */
typedef struct {
    uint64_t hash;
    uint32_t calls;
} call_log_t;

#define LOG_INIT {UINT64_C(14695981039346656037), 0}

static void log_bytes(call_log_t *log, const void *data, size_t size)
{
    const uint8_t *p = (const uint8_t *) data;
    for (size_t i = 0; i < size; i++)
        log->hash = (log->hash ^ p[i]) * UINT64_C(1099511628211);
}

static void log_call(call_log_t *log, int kind, const void *a, size_t size)
{
    log->calls++;
    log_bytes(log, &kind, sizeof(kind));
    log_bytes(log, a, size);
}

static void log_box(iui_rect_t r, float radius, uint32_t color, void *user)
{
    float v[5] = {r.x, r.y, r.width, r.height, radius};
    log_call(user, 1, v, sizeof(v));
    log_call(user, 1, &color, sizeof(color));
}

static void log_text(float x,
                     float y,
                     const char *text,
                     uint32_t color,
                     void *user)
{
    float v[2] = {x, y};
    log_call(user, 2, v, sizeof(v));
    log_call(user, 2, text, strlen(text) + 1);
    log_call(user, 2, &color, sizeof(color));
}

static void log_clip(uint16_t a, uint16_t b, uint16_t c, uint16_t d, void *user)
{
    uint16_t v[4] = {a, b, c, d};
    log_call(user, 3, v, sizeof(v));
}

static float log_text_width(const char *text, void *user)
{
    (void) user;
    return 7.f * (float) strlen(text);
}

static void log_line(float x0,
                     float y0,
                     float x1,
                     float y1,
                     float w,
                     uint32_t color,
                     void *user)
{
    float v[5] = {x0, y0, x1, y1, w};
    log_call(user, 4, v, sizeof(v));
    log_call(user, 4, &color, sizeof(color));
}

static void log_circle(float cx,
                       float cy,
                       float r,
                       uint32_t fill,
                       uint32_t stroke,
                       float sw,
                       void *user)
{
    float v[4] = {cx, cy, r, sw};
    uint32_t c[2] = {fill, stroke};
    log_call(user, 5, v, sizeof(v));
    log_call(user, 5, c, sizeof(c));
}

static void log_arc(float cx,
                    float cy,
                    float r,
                    float a0,
                    float a1,
                    float w,
                    uint32_t color,
                    void *user)
{
    float v[6] = {cx, cy, r, a0, a1, w};
    log_call(user, 6, v, sizeof(v));
    log_call(user, 6, &color, sizeof(color));
}

static void log_move(float x, float y, void *user)
{
    float v[2] = {x, y};
    log_call(user, 7, v, sizeof(v));
}

static void log_line_to(float x, float y, void *user)
{
    float v[2] = {x, y};
    log_call(user, 10, v, sizeof(v));
}

static void
log_curve(float a, float b, float c, float d, float e, float f, void *user)
{
    float v[6] = {a, b, c, d, e, f};
    log_call(user, 8, v, sizeof(v));
}

static void log_stroke(float w, uint32_t color, void *user)
{
    log_call(user, 9, &w, sizeof(w));
    log_call(user, 9, &color, sizeof(color));
}

static iui_renderer_t log_renderer(call_log_t *log, bool with_text)
{
    iui_renderer_t r = {.draw_box = log_box,
                        .set_clip_rect = log_clip,
                        .draw_line = log_line,
                        .draw_circle = log_circle,
                        .draw_arc = log_arc,
                        .user = log};
    if (with_text) {
        r.draw_text = log_text;
        r.text_width = log_text_width;
    }
    return r;
}

static const iui_vector_t g_log_vector = {.path_move = log_move,
                                          .path_line = log_line_to,
                                          .path_curve = log_curve,
                                          .path_stroke = log_stroke};

/* Roomy storage for whole scenes: vector text records every glyph point */
#define CB_TEST_COMMANDS (1u << 17)
#define CB_TEST_CLIPS 512u
#define CB_TEST_TEXT (1u << 16)

typedef struct {
    iui_cmdbuf_t buf;
    iui_cmd_t *cmds;
    iui_cmd_clip_t *clips;
    char *text;
} cb_storage_t;

static bool cb_storage_open(cb_storage_t *st,
                            uint32_t cmds,
                            uint32_t clips,
                            uint32_t text)
{
    st->cmds = calloc(cmds ? cmds : 1, sizeof(*st->cmds));
    st->clips = calloc(clips ? clips : 1, sizeof(*st->clips));
    st->text = calloc(text ? text : 1, 1);
    if (!st->cmds || !st->clips || !st->text)
        return false;
    iui_cmdbuf_init(&st->buf, st->cmds, cmds, st->clips, clips, st->text, text);
    return true;
}

static void cb_storage_close(cb_storage_t *st)
{
    free(st->cmds);
    free(st->clips);
    free(st->text);
}

static iui_context *cb_make_ctx(void **buffer, const iui_config_t *base)
{
    *buffer = malloc(iui_min_memory_size());
    if (!*buffer)
        return NULL;
    iui_config_t cfg = *base;
    cfg.buffer = *buffer;
    cfg.buffer_size = iui_min_memory_size();
    cfg.font_height = 16.f;
    iui_context *ui = iui_init(&cfg);
    if (!ui) {
        free(*buffer);
        *buffer = NULL;
    }
    return ui;
}

#define CB_FRAMES 3u

/* A frame is clean when nothing was dropped, and the buffered context reports
 * what the direct one does. A scene that opens more windows than the library
 * holds (IUI_MAX_WINDOWS) loses the extra ones in both alike, and only that is
 * expected then.
 */
static bool cb_frame_clean(const bench_scene_t *sc,
                           const iui_context *direct,
                           const iui_context *buffered)
{
    iui_status st = iui_get_status(buffered);
    iui_status_detail_t detail = iui_get_status_detail(buffered);
    if (st != iui_get_status(direct) || detail != iui_get_status_detail(direct))
        return false;
    return st == IUI_OK || (sc->windows > IUI_MAX_WINDOWS &&
                            st == IUI_ERR_CAPACITY &&
                            detail == IUI_DETAIL_WINDOWS);
}

/* Every scene, vector text on the software rasterizer: the framebuffer of a
 * frame drawn directly equals the one of the same frame recorded and replayed,
 * for several frames of one context.
 */
static void test_cmdbuf_raster_equality(void)
{
    TEST(cmdbuf_raster_equality);
    bench_scenes_init();
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        iui_port_ctx *direct =
            g_iui_port.init(BENCH_SCREEN_W, BENCH_SCREEN_H, "cmdbuf-direct");
        iui_port_ctx *replay =
            g_iui_port.init(BENCH_SCREEN_W, BENCH_SCREEN_H, "cmdbuf-replay");
        ASSERT_NOT_NULL(direct);
        ASSERT_NOT_NULL(replay);
        g_iui_port.configure(direct);
        g_iui_port.configure(replay);
        iui_renderer_t dr = g_iui_port.get_renderer_callbacks(direct);
        iui_renderer_t rr = g_iui_port.get_renderer_callbacks(replay);
        const iui_vector_t *dv = g_iui_port.get_vector_callbacks(direct);
        const iui_vector_t *rv = g_iui_port.get_vector_callbacks(replay);
        ASSERT_NOT_NULL(iui_headless_get_framebuffer(direct));

        cb_storage_t st;
        ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                    CB_TEST_TEXT));
        iui_cmdbuf_wrap(&st.buf, &rr, rv);
        void *b1, *b2;
        iui_context *u1 =
            cb_make_ctx(&b1, &(iui_config_t) {.renderer = dr, .vector = dv});
        iui_context *u2 =
            cb_make_ctx(&b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                              .vector = st.buf.vector_ops});
        ASSERT_NOT_NULL(u1);
        ASSERT_NOT_NULL(u2);
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        ASSERT_TRUE(iui_set_renderer_ext(u2, &ext));

        int width, height;
        iui_headless_get_framebuffer_size(direct, &width, &height);
        size_t bytes =
            iui_headless_get_framebuffer_stride(direct) * (size_t) height;
        bool same = true, status_ok = true, used = false;
        for (unsigned frame = 0; frame < CB_FRAMES && same; frame++) {
            g_iui_port.begin_frame(direct);
            g_iui_port.begin_frame(replay);
            sc->fn(u1, frame);
            iui_cmdbuf_reset(&st.buf);
            sc->fn(u2, frame);
            status_ok = status_ok && cb_frame_clean(sc, u1, u2) &&
                        st.buf.dropped_total == 0;
            used = used || st.buf.cmd_count > 0;
            /* Replay after the frame, with the port's own callbacks */
            iui_cmdbuf_replay(&st.buf, &rr, rv);
            same = memcmp(iui_headless_get_framebuffer(direct),
                          iui_headless_get_framebuffer(replay), bytes) == 0;
        }
        if (g_verbose)
            printf("\n    %-9s %6u commands %3u clips %5u text bytes (%zu B)",
                   sc->name, st.buf.cmd_peak, st.buf.clip_peak,
                   st.buf.text_peak, iui_cmdbuf_peak_bytes(&st.buf));
        free(b1);
        free(b2);
        cb_storage_close(&st);
        g_iui_port.shutdown(direct);
        g_iui_port.shutdown(replay);
        if (!used || !status_ok || !same) {
            printf("  [scene %s] used=%d status_ok=%d same=%d\n", sc->name,
                   used, status_ok, same);
            FAIL("buffered frame differs from direct frame");
            return;
        }
    }
    PASS();
}

/* The same with a renderer that has raster text: the call streams (box, text,
 * clip, line, circle, arc) are identical, in order and in every argument.
 */
static void test_cmdbuf_call_stream_equality(void)
{
    TEST(cmdbuf_call_stream_equality);
    bench_scenes_init();
    for (size_t i = 0; i < bench_scene_count(); i++) {
        const bench_scene_t *sc = bench_scene_at(i);
        call_log_t direct_log = LOG_INIT;
        call_log_t replay_log = direct_log;
        iui_renderer_t dr = log_renderer(&direct_log, true);
        iui_renderer_t rr = log_renderer(&replay_log, true);
        cb_storage_t st;
        ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                    CB_TEST_TEXT));
        iui_cmdbuf_wrap(&st.buf, &rr, &g_log_vector);
        void *b1, *b2;
        iui_context *u1 = cb_make_ctx(
            &b1, &(iui_config_t) {.renderer = dr, .vector = &g_log_vector});
        iui_context *u2 =
            cb_make_ctx(&b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                              .vector = st.buf.vector_ops});
        ASSERT_NOT_NULL(u1);
        ASSERT_NOT_NULL(u2);
        iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
        ASSERT_TRUE(iui_set_renderer_ext(u2, &ext));
        bool ok = true, text_seen = false;
        for (unsigned frame = 0; frame < CB_FRAMES; frame++) {
            sc->fn(u1, frame);
            iui_cmdbuf_reset(&st.buf);
            sc->fn(u2, frame);
            ok = ok && cb_frame_clean(sc, u1, u2) && st.buf.dropped_total == 0;
            /* Any frame may hold the text: a dropped window leaves none */
            for (uint32_t c = 0; c < st.buf.cmd_count; c++)
                text_seen = text_seen || st.buf.cmds[c].kind == IUI_CMD_TEXT;
            iui_cmdbuf_replay(&st.buf, &rr, &g_log_vector);
        }
        bool same = direct_log.hash == replay_log.hash &&
                    direct_log.calls == replay_log.calls;
        free(b1);
        free(b2);
        cb_storage_close(&st);
        if (!ok || !same || direct_log.calls == 0 || !text_seen) {
            printf("  [scene %s] ok=%d same=%d calls=%u text=%d\n", sc->name,
                   ok, same, direct_log.calls, text_seen);
            FAIL("recorded call stream differs from the direct one");
            return;
        }
    }
    PASS();
}

/* Replay is repeatable and leaves the buffer as it was, so each band of a frame
 * sees the same commands
 */
static void test_cmdbuf_replay_repeatable(void)
{
    TEST(cmdbuf_replay_repeatable);
    call_log_t first = LOG_INIT;
    call_log_t second = first;
    iui_renderer_t r1 = log_renderer(&first, true);
    iui_renderer_t r2 = log_renderer(&second, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 64, 8, 256));
    iui_cmdbuf_wrap(&st.buf, &r1, NULL);
    ASSERT_TRUE(st.buf.vector_ops == NULL);
    st.buf.renderer.set_clip_rect(1, 2, 3, 4, &st.buf);
    st.buf.renderer.draw_box((iui_rect_t) {1, 2, 3, 4}, 2.f, 0x80112233,
                             &st.buf);
    st.buf.renderer.draw_text(5.f, 6.f, "hello", 0xFF000000, &st.buf);
    ASSERT_TRUE(iui_cmdbuf_replay(&st.buf, &r1, NULL));
    ASSERT_TRUE(iui_cmdbuf_replay(&st.buf, &r2, NULL));
    ASSERT_EQ(first.calls, second.calls);
    ASSERT_TRUE(first.hash == second.hash);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    cb_storage_close(&st);
    PASS();
}

/* Each table has its own limit; an over-full one drops the call, and the drop
 * is reported once
 */
static void test_cmdbuf_table_limits(void)
{
    TEST(cmdbuf_table_limits);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;

    /* Commands: the third call does not fit */
    ASSERT_TRUE(cb_storage_open(&st, 2, 8, 256));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    for (int i = 0; i < 3; i++)
        st.buf.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 2u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    cb_storage_close(&st);

    /* Clips: a repeated rectangle costs a command but no table entry; a new
     * one past the limit is dropped
     */
    ASSERT_TRUE(cb_storage_open(&st, 16, 2, 256));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    st.buf.renderer.set_clip_rect(0, 0, 9, 9, &st.buf);
    st.buf.renderer.set_clip_rect(0, 0, 9, 9, &st.buf);
    st.buf.renderer.set_clip_rect(1, 1, 9, 9, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_EQ(st.buf.clip_count, 2u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    st.buf.renderer.set_clip_rect(2, 2, 9, 9, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_EQ(st.buf.clip_count, 2u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    /* a known rectangle is still accepted */
    st.buf.renderer.set_clip_rect(1, 1, 9, 9, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 4u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    cb_storage_close(&st);

    /* Text bytes: "abc" takes 4 with its terminator, so a second does not fit
     * in 6 and takes no command either
     */
    ASSERT_TRUE(cb_storage_open(&st, 16, 8, 6));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    st.buf.renderer.draw_text(0.f, 0.f, "abc", 1, &st.buf);
    st.buf.renderer.draw_text(0.f, 0.f, "abc", 1, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 1u);
    ASSERT_EQ(st.buf.text_len, 4u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    st.buf.renderer.draw_text(0.f, 0.f, "a", 1, &st.buf);
    ASSERT_EQ(st.buf.text_len, 6u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    iui_cmdbuf_reset(&st.buf);
    ASSERT_EQ(st.buf.cmd_count, 0u);
    ASSERT_EQ(st.buf.text_len, 0u);
    ASSERT_EQ(st.buf.text_peak, 6u);
    cb_storage_close(&st);

    /* A path is kept whole or not at all: the command table has room for the
     * move and the line of the path, not for its stroke
     */
    const iui_vector_t *vec = &g_log_vector;
    ASSERT_TRUE(cb_storage_open(&st, 3, 2, 8));
    iui_cmdbuf_wrap(&st.buf, &real, vec);
    st.buf.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_line(1.f, 1.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 1u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&st.buf));
    /* the next path is recorded whole once there is room */
    iui_cmdbuf_reset(&st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_line(1.f, 1.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 3u);
    ASSERT_FALSE(iui_cmdbuf_take_overflow(&st.buf));
    /* a path that overflows at its second point drops the rest, the stroke
     * included, and the following path starts clean
     */
    iui_cmdbuf_reset(&st.buf);
    st.buf.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_line(1.f, 1.f, &st.buf);
    st.buf.vector_ops->path_line(2.f, 2.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 1u);
    iui_cmdbuf_reset(&st.buf);
    iui_cmdbuf_take_overflow(&st.buf);
    st.buf.vector_ops->path_move(0.f, 0.f, &st.buf);
    st.buf.vector_ops->path_stroke(1.f, 2, &st.buf);
    ASSERT_EQ(st.buf.cmd_count, 2u);
    cb_storage_close(&st);
    ASSERT_EQ(iui_cmdbuf_bytes(UINT32_MAX, UINT32_MAX, UINT32_MAX) >=
                  (size_t) UINT32_MAX,
              1);

    /* No storage: everything is dropped, nothing is written */
    iui_cmdbuf_t none;
    iui_cmdbuf_init(&none, NULL, 9, NULL, 9, NULL, 9);
    iui_cmdbuf_wrap(&none, &real, NULL);
    none.renderer.draw_box((iui_rect_t) {0, 0, 1, 1}, 0.f, 1, &none);
    none.renderer.set_clip_rect(0, 0, 1, 1, &none);
    none.renderer.draw_text(0.f, 0.f, "x", 1, &none);
    ASSERT_EQ(none.cmd_count, 0u);
    ASSERT_TRUE(iui_cmdbuf_take_overflow(&none));
    PASS();
}

/* The recorder offers only what the renderer it wraps offers, so the core
 * takes the same paths
 */
static void test_cmdbuf_mirrors_capabilities(void)
{
    TEST(cmdbuf_mirrors_capabilities);
    iui_cmdbuf_t cb;
    iui_cmdbuf_init(&cb, NULL, 0, NULL, 0, NULL, 0);
    iui_renderer_t bare = {.draw_box = log_box, .set_clip_rect = log_clip};
    iui_cmdbuf_wrap(&cb, &bare, &g_log_vector);
    ASSERT_NOT_NULL(cb.renderer.draw_box);
    ASSERT_NOT_NULL(cb.renderer.set_clip_rect);
    ASSERT_TRUE(cb.renderer.draw_text == NULL);
    ASSERT_TRUE(cb.renderer.text_width == NULL);
    ASSERT_TRUE(cb.renderer.draw_line == NULL);
    ASSERT_TRUE(cb.renderer.draw_circle == NULL);
    ASSERT_TRUE(cb.renderer.draw_arc == NULL);
    ASSERT_TRUE(cb.renderer.user == &cb);
    ASSERT_NOT_NULL(cb.vector_ops);
    PASS();
}

/* A frame that does not fit reports through iui_get_status() at the frame's
 * end, the replay still draws what was kept, and the next frame starts clean
 */
static void test_cmdbuf_overflow_reaches_status(void)
{
    TEST(cmdbuf_overflow_reaches_status);
    bench_scenes_init();
    const bench_scene_t *sc = bench_scene_find("settings");
    ASSERT_NOT_NULL(sc);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 16, 4, 64));
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    void *buffer;
    iui_context *ui =
        cb_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));

    iui_cmdbuf_reset(&st.buf);
    sc->fn(ui, 0);
    ASSERT_EQ(iui_get_status(ui), IUI_ERR_CAPACITY);
    ASSERT_EQ(iui_get_status_detail(ui), IUI_DETAIL_COMMAND_BUFFER);
    ASSERT_EQ(st.buf.cmd_count, 16u);
    ASSERT_TRUE(st.buf.dropped_total > 0);
    iui_cmdbuf_replay(&st.buf, &real, NULL);
    ASSERT_TRUE(log.calls > 0);

    /* An empty window fits: the flag was taken, so the status is clear */
    iui_cmdbuf_reset(&st.buf);
    iui_begin_frame(ui, 0.016f);
    iui_end_frame(ui);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);

    /* Without the extension nothing is reported: the buffer is the port's */
    ASSERT_TRUE(iui_set_renderer_ext(ui, NULL));
    iui_cmdbuf_reset(&st.buf);
    sc->fn(ui, 1);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* The default capacities hold a small frame (a dialog over a scrim) and
 * report nothing, and the storage they need is what iui_cmdbuf_bytes() says
 */
static void test_cmdbuf_default_capacities(void)
{
    TEST(cmdbuf_default_capacities);
    bench_scenes_init();
    const bench_scene_t *sc = bench_scene_find("dialog");
    ASSERT_NOT_NULL(sc);
    call_log_t log = LOG_INIT;
    iui_renderer_t real = log_renderer(&log, true);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, IUI_CMD_BUF_COMMANDS, IUI_CMD_BUF_CLIPS,
                                IUI_CMD_BUF_TEXT_BYTES));
    ASSERT_EQ(iui_cmdbuf_bytes(IUI_CMD_BUF_COMMANDS, IUI_CMD_BUF_CLIPS,
                               IUI_CMD_BUF_TEXT_BYTES),
              IUI_CMD_BUF_COMMANDS * sizeof(iui_cmd_t) +
                  IUI_CMD_BUF_CLIPS * sizeof(iui_cmd_clip_t) +
                  IUI_CMD_BUF_TEXT_BYTES);
    iui_cmdbuf_wrap(&st.buf, &real, &g_log_vector);
    void *buffer;
    iui_context *ui =
        cb_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                              .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));
    sc->fn(ui, 0);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    ASSERT_TRUE(st.buf.cmd_count > 0);
    ASSERT_TRUE(st.buf.cmd_peak <= IUI_CMD_BUF_COMMANDS);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

/* Band rendering (iui_raster_ctx_set_band, iui_cmdbuf_replay_bands) */

/* Band storage rows are addressed by screen row minus the band's first row,
 * drawing and clips stop at the band, a short last band is cut, and a bad
 * band is refused.
 */
static void test_raster_band_api(void)
{
    TEST(raster_band_api);
    uint32_t store[8 * 4]; /* 4 rows of 8 */
    iui_raster_ctx_t r;
    ASSERT_FALSE(iui_raster_setup_band_format(&r, store, 8, 0, 4, 0,
                                              IUI_PIXEL_ARGB8888));
    ASSERT_FALSE(iui_raster_setup_band_format(&r, store, 8, 10, 0, 0,
                                              IUI_PIXEL_ARGB8888));
    ASSERT_TRUE(iui_raster_setup_band_format(&r, store, 8, 10, 4, 0,
                                             IUI_PIXEL_ARGB8888));
    ASSERT_EQ(r.height, 10);
    ASSERT_EQ(r.band_y0, 0);
    ASSERT_EQ(r.band_y1, 4);

    ASSERT_FALSE(iui_raster_ctx_set_band(&r, -1, 4));
    ASSERT_FALSE(iui_raster_ctx_set_band(&r, 10, 4));
    ASSERT_FALSE(iui_raster_ctx_set_band(&r, 0, 0));
    ASSERT_FALSE(iui_raster_ctx_set_band(&r, 0, 5)); /* more than the storage */
    ASSERT_EQ(r.band_y1, 4);

    /* The last band is short: rows 8 and 9 */
    ASSERT_TRUE(iui_raster_ctx_set_band(&r, 8, 4));
    ASSERT_EQ(r.band_y1, 10);
    ASSERT_EQ(r.clip_min_y, 8);
    ASSERT_EQ(r.clip_max_y, 10);
    memset(store, 0, sizeof(store));
    iui_raster_clear(&r, 0xFF112233);
    ASSERT_EQ(store[0], 0xFF112233u);
    ASSERT_EQ(store[1 * 8 + 7], 0xFF112233u); /* screen row 9 */
    ASSERT_EQ(store[2 * 8], 0u);              /* storage row 2 is untouched */
    ASSERT_EQ(iui_raster_get(&r, 3, 9), 0xFF112233u);

    /* A clip from outside the band is cut to it; drawing outside is ignored */
    iui_raster_set_clip(&r, 0, 0, 8, 100);
    ASSERT_EQ(r.clip_min_y, 8);
    ASSERT_EQ(r.clip_max_y, 10);
    iui_raster_pixel(&r, 1, 7, 0xFFFFFFFF);
    iui_raster_pixel(&r, 1, 10, 0xFFFFFFFF);
    iui_raster_pixel(&r, 1, 8, 0xFF000001);
    ASSERT_EQ(store[1], 0xFF000001u);
    iui_raster_set_clip(&r, 0, 9, 8, 100);
    ASSERT_EQ(r.clip_min_y, 9);
    iui_raster_reset_clip(&r);
    ASSERT_EQ(r.clip_min_y, 8);
    ASSERT_EQ(r.clip_max_y, 10);
    PASS();
}

/* A surface resized to the size it has goes back to its first band */
static void test_band_surface_resize_resets(void)
{
    TEST(band_surface_resize_resets);
    iui_sw_surface_t s = {0};
    ASSERT_FALSE(iui_sw_surface_resize_band_format(&s, 16, 10, 11, 1.f,
                                                   IUI_PIXEL_RGB565));
    ASSERT_TRUE(iui_sw_surface_resize_band_format(&s, 16, 10, 4, 1.f,
                                                  IUI_PIXEL_RGB565));
    ASSERT_EQ(s.raster.rows, 4);
    ASSERT_TRUE(iui_sw_surface_set_band(&s, 8, 4));
    ASSERT_EQ(s.raster.band_y1, 10);
    ASSERT_FALSE(iui_sw_surface_set_band(&s, 10, 4));
    ASSERT_TRUE(iui_sw_surface_resize_band_format(&s, 16, 10, 4, 1.f,
                                                  IUI_PIXEL_RGB565));
    ASSERT_EQ(s.raster.band_y0, 0);
    ASSERT_EQ(s.raster.band_y1, 4);
    iui_sw_surface_free(&s);
    PASS();
}

/* Raw pixels of a surface: the band rows, stride_bytes apart */
typedef struct {
    iui_sw_surface_t *s;
    uint8_t *frame; /* assembled screen, the same stride as the surface */
    size_t stride;
    uint32_t bg;
} band_sink_t;

static bool band_begin(int y0, int rows, void *user)
{
    band_sink_t *k = (band_sink_t *) user;
    if (!iui_sw_surface_set_band(k->s, y0, rows))
        return false;
    iui_sw_surface_begin(k->s, k->bg);
    return true;
}

static bool band_done(int y0, int rows, void *user)
{
    band_sink_t *k = (band_sink_t *) user;
    memcpy(k->frame + (size_t) y0 * k->stride, k->s->pixels,
           (size_t) rows * k->stride);
    return true;
}

#define BAND_FRAMES 2u

/* Every scene in ARGB8888 and RGB565: the frame recorded once and replayed
 * band by band, for band heights that divide the screen, that leave a short
 * last band, that are one row and that cover it all, is the same byte for
 * byte as the frame drawn straight into a full framebuffer. The UI runs once
 * per frame whatever the band height.
 */
static void test_band_raster_equality(void)
{
    TEST(band_raster_equality);
    static const int heights[] = {1, 7, 20, 64, 333, 799, BENCH_SCREEN_H};
    static const iui_pixel_format_t formats[] = {IUI_PIXEL_ARGB8888,
                                                 IUI_PIXEL_RGB565};
    const uint32_t bg = iui_make_color(40, 44, 52, 255);
    bench_scenes_init();
    for (size_t f = 0; f < sizeof(formats) / sizeof(formats[0]); f++) {
        for (size_t i = 0; i < bench_scene_count(); i++) {
            const bench_scene_t *sc = bench_scene_at(i);
            iui_sw_surface_t full = {0}, part = {0};
            ASSERT_TRUE(iui_sw_surface_resize_format(
                &full, BENCH_SCREEN_W, BENCH_SCREEN_H, 1.f, formats[f]));
            iui_renderer_t dr = {0}, br = {0};
            iui_vector_t dv = {0}, bv = {0};
            iui_sw_surface_bind(&full, &dr, &dv);
            iui_sw_surface_bind(&part, &br, &bv);
            size_t bytes = iui_raster_buffer_bytes(BENCH_SCREEN_H,
                                                   full.raster.stride_bytes);
            uint8_t *frame = calloc(1, bytes);
            cb_storage_t st;
            ASSERT_NOT_NULL(frame);
            ASSERT_TRUE(cb_storage_open(&st, CB_TEST_COMMANDS, CB_TEST_CLIPS,
                                        CB_TEST_TEXT));
            iui_cmdbuf_wrap(&st.buf, &br, &bv);
            void *b1, *b2;
            iui_context *u1 = cb_make_ctx(
                &b1, &(iui_config_t) {.renderer = dr, .vector = &dv});
            iui_context *u2 =
                cb_make_ctx(&b2, &(iui_config_t) {.renderer = st.buf.renderer,
                                                  .vector = st.buf.vector_ops});
            ASSERT_NOT_NULL(u1);
            ASSERT_NOT_NULL(u2);
            iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
            ASSERT_TRUE(iui_set_renderer_ext(u2, &ext));

            bool same = true, status_ok = true, replay_ok = true;
            int bad_height = 0;
            for (unsigned frame_no = 0; frame_no < BAND_FRAMES && same;
                 frame_no++) {
                iui_sw_surface_begin(&full, bg);
                sc->fn(u1, frame_no);
                iui_cmdbuf_reset(&st.buf);
                sc->fn(u2, frame_no);
                status_ok = status_ok && iui_get_status(u2) == IUI_OK;
                for (size_t h = 0;
                     h < sizeof(heights) / sizeof(heights[0]) && same; h++) {
                    ASSERT_TRUE(iui_sw_surface_resize_band_format(
                        &part, BENCH_SCREEN_W, BENCH_SCREEN_H, heights[h], 1.f,
                        formats[f]));
                    ASSERT_EQ(part.raster.stride_bytes,
                              full.raster.stride_bytes);
                    memset(frame, 0xA5, bytes);
                    band_sink_t sink = {&part, frame, full.raster.stride_bytes,
                                        bg};
                    replay_ok = iui_cmdbuf_replay_bands(
                                    &st.buf, &br, &bv, BENCH_SCREEN_H,
                                    heights[h], band_begin, band_done, &sink) &&
                                replay_ok;
                    same = memcmp(full.pixels, frame, bytes) == 0;
                    bad_height = same ? 0 : heights[h];
                }
            }
            free(b1);
            free(b2);
            cb_storage_close(&st);
            free(frame);
            iui_sw_surface_free(&full);
            iui_sw_surface_free(&part);
            if (!same || !status_ok || !replay_ok) {
                printf(
                    "  [scene %s format %d] same=%d (band %d) status=%d "
                    "replay=%d\n",
                    sc->name, (int) formats[f], same, bad_height, status_ok,
                    replay_ok);
                FAIL("banded frame differs from full frame");
                return;
            }
        }
    }
    PASS();
}

/* Bands that cover no rows or a bad target stop the replay */
static bool band_refuse(int y0, int rows, void *user)
{
    (void) rows;
    (*(int *) user)++;
    return y0 < 20;
}

static void test_band_replay_stops(void)
{
    TEST(band_replay_stops);
    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 8, 2, 8));
    iui_renderer_t rr = {0};
    iui_cmdbuf_wrap(&st.buf, &rr, NULL);
    int calls = 0;
    ASSERT_FALSE(
        iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 0, 10, NULL, NULL, NULL));
    ASSERT_FALSE(
        iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 100, 0, NULL, NULL, NULL));
    ASSERT_TRUE(
        iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 25, 10, NULL, NULL, NULL));
    /* bands at 0, 10, 20: the third is refused, the fourth never asked */
    ASSERT_FALSE(iui_cmdbuf_replay_bands(&st.buf, &rr, NULL, 100, 10,
                                         band_refuse, NULL, &calls));
    ASSERT_EQ(calls, 3);
    cb_storage_close(&st);
    PASS();
}

/* Bitmap font (ports/port-font.h) */

/* A glyph is 5x7 dots of IUI_FONT5X7_DOT pixels in a 6-dot cell; a byte that
 * is not printable ASCII draws '?'; the text is cut by the clip
 */
static void test_font5x7_draws_and_measures(void)
{
    TEST(font5x7_draws_and_measures);
    const int d = IUI_FONT5X7_DOT;
    ASSERT_EQ(iui_font5x7_text_width("", NULL), 0.f);
    ASSERT_EQ(iui_font5x7_text_width("abc", NULL),
              3.f * IUI_FONT5X7_ADVANCE * d);

    iui_sw_surface_t s = {0};
    ASSERT_TRUE(iui_sw_surface_resize(&s, 40, 24, 1.f));
    iui_sw_surface_begin(&s, 0xFF000000);
    /* '!' is column 2 only: rows 0-4 and row 6 */
    iui_font5x7_draw_text(0.f, 0.f, "!", 0xFFFFFFFF, &s);
    ASSERT_EQ(iui_raster_get(&s.raster, 2 * d, 0), 0xFFFFFFFFu);
    ASSERT_EQ(iui_raster_get(&s.raster, 2 * d + d - 1, 5 * d - 1), 0xFFFFFFFFu);
    ASSERT_EQ(iui_raster_get(&s.raster, 2 * d, 5 * d), 0xFF000000u);
    ASSERT_EQ(iui_raster_get(&s.raster, 2 * d, 6 * d), 0xFFFFFFFFu);
    ASSERT_EQ(iui_raster_get(&s.raster, 1 * d, 0), 0xFF000000u);
    ASSERT_EQ(iui_raster_get(&s.raster, 3 * d, 0), 0xFF000000u);

    /* Second glyph one advance to the right; an unknown byte is '?' */
    iui_sw_surface_t q = {0};
    ASSERT_TRUE(iui_sw_surface_resize(&q, 40, 24, 1.f));
    iui_sw_surface_begin(&q, 0xFF000000);
    iui_sw_surface_begin(&s, 0xFF000000);
    iui_font5x7_draw_text(0.f, 0.f, "?", 0xFFFFFFFF, &s);
    iui_font5x7_draw_text(0.f, 0.f, "\x80", 0xFFFFFFFF, &q);
    ASSERT_TRUE(memcmp(s.pixels, q.pixels, (size_t) 40 * 24 * 4) == 0);
    iui_sw_surface_begin(&q, 0xFF000000);
    iui_font5x7_draw_text(0.f, 0.f, " !", 0xFFFFFFFF, &q);
    ASSERT_EQ(iui_raster_get(&q.raster, IUI_FONT5X7_ADVANCE * d + 2 * d, 0),
              0xFFFFFFFFu);

    /* The clip cuts the text */
    iui_sw_surface_begin(&q, 0xFF000000);
    iui_raster_set_clip(&q.raster, 0, 0, 3 * d, 24);
    iui_font5x7_draw_text(0.f, 0.f, "!", 0xFFFFFFFF, &q);
    ASSERT_EQ(iui_raster_get(&q.raster, 2 * d, 0), 0xFFFFFFFFu);
    iui_sw_surface_begin(&q, 0xFF000000);
    iui_raster_set_clip(&q.raster, 0, 0, 2 * d, 24);
    iui_font5x7_draw_text(0.f, 0.f, "!", 0xFFFFFFFF, &q);
    ASSERT_EQ(iui_raster_get(&q.raster, 2 * d, 0), 0xFF000000u);

    /* NaN and huge origins draw nothing */
    iui_sw_surface_begin(&q, 0xFF000000);
    iui_font5x7_draw_text(NAN, 0.f, "!", 0xFFFFFFFF, &q);
    iui_font5x7_draw_text(0.f, 1e30f, "!", 0xFFFFFFFF, &q);
    ASSERT_EQ(iui_raster_get(&q.raster, 2 * d, 0), 0xFF000000u);
    iui_sw_surface_free(&s);
    iui_sw_surface_free(&q);
    PASS();
}

/* The settings fixture at 320x240 with the bitmap font is a few dozen commands
 * (one per string); with the vector font it is thousands and does not fit the
 * 12 KiB of command storage of the Cortex-M4 port. The context is sized for
 * the test configuration, so only the command counts are checked.
 */
static void test_fixture_settings_command_storage(void)
{
    TEST(fixture_settings_command_storage);
    iui_sw_surface_t s = {0}; /* no pixels: recording only */
    iui_renderer_t real;
    iui_vector_t vec;
    iui_sw_surface_bind(&s, &real, &vec);

    cb_storage_t st;
    ASSERT_TRUE(cb_storage_open(&st, 8192, 64, 8192));
    void *buffer;
    iui_context *ui;

    /* Vector text: one command per glyph stroke */
    iui_cmdbuf_wrap(&st.buf, &real, &vec);
    ui = cb_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer,
                                               .vector = st.buf.vector_ops});
    ASSERT_NOT_NULL(ui);
    fixture_settings_frame(ui, 320.f, 240.f);
    ASSERT_TRUE(st.buf.cmd_count * sizeof(iui_cmd_t) > 12288);
    free(buffer);

    /* Bitmap text: one command per string */
    iui_sw_bind_font5x7(&real);
    iui_cmdbuf_init(&st.buf, st.cmds, 8192, st.clips, 64, st.text, 8192);
    iui_cmdbuf_wrap(&st.buf, &real, NULL);
    ui = cb_make_ctx(&buffer, &(iui_config_t) {.renderer = st.buf.renderer});
    ASSERT_NOT_NULL(ui);
    iui_renderer_ext_t ext = iui_cmdbuf_renderer_ext();
    ASSERT_TRUE(iui_set_renderer_ext(ui, &ext));
    fixture_settings_frame(ui, 320.f, 240.f);
    ASSERT_EQ(iui_get_status(ui), IUI_OK);
    ASSERT_TRUE(st.buf.cmd_count > 0);
    ASSERT_TRUE(iui_cmdbuf_bytes(st.buf.cmd_count, st.buf.clip_count,
                                 st.buf.text_len) < 12288);
    free(buffer);
    cb_storage_close(&st);
    PASS();
}

static void run_cmdbuf_tests(void)
{
    test_cmdbuf_default_capacities();
    test_cmdbuf_raster_equality();
    test_cmdbuf_call_stream_equality();
    test_cmdbuf_replay_repeatable();
    test_cmdbuf_table_limits();
    test_cmdbuf_mirrors_capabilities();
    test_cmdbuf_overflow_reaches_status();
    test_raster_band_api();
    test_band_surface_resize_resets();
    test_band_raster_equality();
    test_band_replay_stops();
    test_font5x7_draws_and_measures();
    test_fixture_settings_command_storage();
}

/* Found by fuzz-raster: a rectangle sized to overflow int. The far edges were
 * summed in int, so an edge past INT_MAX wrapped (undefined behavior): a span
 * that should have been clipped away filled the whole row.
 */
static void test_fuzz_raster_fill_rect_extreme_sizes(void)
{
    TEST(fuzz_raster_fill_rect_extreme_sizes);
    uint32_t fb[16 * 16] = {0};
    iui_raster_ctx_t r;
    iui_raster_init(&r, fb, 16, 16);

    /* Past the right edge, its far edge beyond INT_MAX: nothing is visible */
    iui_raster_fill_rect(&r, INT_MAX - 3, 0, 8, 4, 0xFFFFFFFFu);
    /* Below the bottom, ending past INT_MAX */
    iui_raster_fill_rect(&r, 0, INT_MAX - 3, 16, 8, 0xFFFFFFFFu);
    /* No width or height is empty, whatever the other edge is */
    iui_raster_fill_rect(&r, 0, INT_MIN, 16, -1, 0xFFFFFFFFu);
    iui_raster_fill_rect(&r, INT_MIN, 0, -1, 16, 0xFFFFFFFFu);
    iui_raster_fill_rect(&r, 0, 0, INT_MIN, 1, 0xFFFFFFFFu);
    iui_raster_fill_rect(&r, 4, 4, 0, 4, 0xFFFFFFFFu);
    for (int i = 0; i < 16 * 16; i++)
        ASSERT_EQ(fb[i], 0u);

    /* A height past INT_MAX from a visible row fills the rows below it */
    iui_raster_fill_rect(&r, 0, 4, 16, INT_MAX, 0xFF0000FFu);
    for (int i = 0; i < 16 * 16; i++)
        ASSERT_EQ(fb[i], i < 4 * 16 ? 0u : 0xFF0000FFu);
    memset(fb, 0, sizeof(fb));

    /* A size that reaches far past both edges covers the framebuffer */
    iui_raster_fill_rect(&r, -5, -5, INT_MAX, INT_MAX, 0xFF00FF00u);
    for (int i = 0; i < 16 * 16; i++)
        ASSERT_EQ(fb[i], 0xFF00FF00u);
    PASS();
}

/* Found by fuzz-raster: a clip with a maximum below its minimum, or outside
 * the band, was stored as given; a drawing distance to it then overflowed
 */
static void test_fuzz_raster_inverted_clip(void)
{
    TEST(fuzz_raster_inverted_clip);
    uint32_t fb[16 * 16] = {0};
    iui_raster_ctx_t r;
    iui_raster_init(&r, fb, 16, 16);

    iui_raster_set_clip(&r, 10, 10, 2, 2);
    ASSERT_TRUE(r.clip_min_x <= r.clip_max_x && r.clip_min_y <= r.clip_max_y);
    iui_raster_set_clip(&r, -5, -5, INT_MIN, INT_MIN);
    ASSERT_TRUE(r.clip_min_x <= r.clip_max_x && r.clip_min_y <= r.clip_max_y);
    ASSERT_TRUE(r.clip_max_x >= 0 && r.clip_max_y >= 0);
    iui_raster_set_clip(&r, INT_MAX, INT_MAX, INT_MAX, INT_MAX);
    ASSERT_TRUE(r.clip_min_x <= 16 && r.clip_min_y <= 16);
    ASSERT_TRUE(r.clip_min_x <= r.clip_max_x && r.clip_min_y <= r.clip_max_y);

    /* Each of them is an empty clip: nothing is drawn, and the rounded corners
     * take their row distances without overflow
     */
    iui_raster_set_clip(&r, 0, 0, INT_MIN, INT_MIN);
    iui_raster_rounded_rect(&r, 0.f, 0.f, 16.f, 16.f, 4.f, 0xFFFFFFFFu);
    iui_raster_circle_fill(&r, 8.f, 8.f, 6.f, 0xFFFFFFFFu);
    for (int i = 0; i < 16 * 16; i++)
        ASSERT_EQ(fb[i], 0u);

    /* A band far down a very tall screen: nothing is drawn, and the distances
     * from a shape above it to the band are taken without overflow (which
     * UBSan reports; the result itself is the same either way)
     */
    uint32_t row[16] = {0};
    iui_raster_ctx_t tall;
    ASSERT_TRUE(iui_raster_setup_band_format(&tall, row, 16, INT_MAX, 1, 0,
                                             IUI_PIXEL_ARGB8888));
    ASSERT_TRUE(iui_raster_ctx_set_band(&tall, INT_MAX - 2, 1));
    iui_raster_rounded_rect(&tall, 0.f, -4.f, 16.f, 16.f, 4.f, 0xFFFFFFFFu);
    iui_raster_circle_fill(&tall, 8.f, -4.f, 6.f, 0xFFFFFFFFu);
    for (int i = 0; i < 16; i++)
        ASSERT_EQ(row[i], 0u);

    /* An ordinary clip is kept as it was */
    iui_raster_set_clip(&r, 2, 3, 9, 11);
    ASSERT_EQ(r.clip_min_x, 2);
    ASSERT_EQ(r.clip_min_y, 3);
    ASSERT_EQ(r.clip_max_x, 9);
    ASSERT_EQ(r.clip_max_y, 11);
    PASS();
}

void run_port_tests(void)
{
    SECTION_BEGIN("Ports");
#ifndef _WIN32
    test_shm_private_object();
    test_shm_second_host_keeps_name();
    test_shm_screenshot_confined();
    test_shm_screenshot_no_links();
    test_shm_event_indices_bounded();
    test_shm_input_queues();
    test_shm_pointer_bounded();
    test_shm_click_after_text();
#endif
    test_raster_far_coords();
    test_raster_layout_checked();
    test_raster_stride_guarded();
    test_fuzz_raster_fill_rect_extreme_sizes();
    test_fuzz_raster_inverted_clip();
    test_headless_stride_export();
    test_path_overflow_flag();
    test_path_overflow_reaches_status();
    test_sw_surface_path_overflow();
    test_sw_surface_pitch_format();
    test_port_key_queue();
    test_port_left_edge_positions();
    test_port_press_after_text();
    run_cmdbuf_tests();
    SECTION_END();
}
