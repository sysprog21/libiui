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
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "common.h"
#include "headless-shm.h"
#include "headless.h"
#include "port.h"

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
 * pick another path.
 */
static void test_shm_screenshot_confined(void)
{
    TEST(shm_screenshot_confined);
    char name[64], dir[] = "/tmp/libiui_test_shotXXXXXX";
    ASSERT_NOT_NULL(mkdtemp(dir));
    char outside[sizeof(dir) + 16], inside[sizeof(dir) + 16];
    snprintf(outside, sizeof(outside), "%s/../escape.png", dir);
    snprintf(inside, sizeof(inside), "%s/ok.png", dir);

    iui_port_ctx *port = port_shm_open(name, sizeof(name), "shot");
    ASSERT_NOT_NULL(port);

    /* No directory set: refused */
    uint32_t no_dir = port_shm_screenshot(port, "ok.png");
    iui_headless_set_shm_screenshot_dir(port, dir);
    uint32_t absolute = port_shm_screenshot(port, outside);
    uint32_t dotdot = port_shm_screenshot(port, "../escape.png");
    uint32_t parent = port_shm_screenshot(port, "..");
    uint32_t plain = port_shm_screenshot(port, "ok.png");
    iui_headless_disable_shm(port);
    g_iui_port.shutdown(port);

    bool saved = access(inside, F_OK) == 0;
    remove(inside);
    bool escaped = access(outside, F_OK) == 0;
    remove(outside);
    rmdir(dir);

    ASSERT_EQ(no_dir, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(absolute, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(dotdot, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(parent, IUI_SHM_STATUS_ERROR);
    ASSERT_EQ(plain, IUI_SHM_STATUS_OK);
    ASSERT_TRUE(saved);
    ASSERT_FALSE(escaped);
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
#endif /* !_WIN32 */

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

void run_port_tests(void)
{
    SECTION_BEGIN("Ports");
#ifndef _WIN32
    test_shm_private_object();
    test_shm_screenshot_confined();
    test_shm_event_indices_bounded();
    test_shm_input_queues();
#endif
    test_port_key_queue();
    SECTION_END();
}
