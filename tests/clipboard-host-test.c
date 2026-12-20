#include "bb10-clipboard.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* Fake libclipboard: a few typed slots and a write clock. */
typedef struct { char type[32]; char* data; unsigned size; } Slot;
typedef struct { Slot slots[4]; uint64_t clock; int fail_set_type; const char* fail_type; } Fake;

static Slot* find(Fake* f, const char* type, int create)
{
    for (int i = 0; i < 4; ++i)
        if (f->slots[i].data && !strcmp(f->slots[i].type, type))
            return &f->slots[i];
    if (!create)
        return NULL;
    for (int i = 0; i < 4; ++i)
        if (!f->slots[i].data) {
            snprintf(f->slots[i].type, sizeof(f->slots[i].type), "%s", type);
            return &f->slots[i];
        }
    return NULL;
}
static int fake_set(void* c, const char* type, unsigned size, const char* buffer)
{
    Fake* f = c;
    if (f->fail_type && !strcmp(f->fail_type, type))
        return -1;
    Slot* s = find(f, type, 1);
    if (!s)
        return -1;
    free(s->data);
    s->data = malloc(size ? size : 1);
    memcpy(s->data, buffer, size);
    s->size = size;
    f->clock++;
    return 0;
}
static int fake_get(void* c, const char* type, char** buffer)
{
    Slot* s = find(c, type, 0);
    *buffer = NULL;
    if (!s)
        return -1;
    *buffer = malloc(s->size ? s->size : 1);
    memcpy(*buffer, s->data, s->size);
    return (int)s->size;
}
static int fake_empty(void* c)
{
    Fake* f = c;
    for (int i = 0; i < 4; ++i) { free(f->slots[i].data); f->slots[i].data = NULL; }
    f->clock++;
    return 0;
}
static int fake_present(void* c, const char* type) { return find(c, type, 0) != NULL; }
static uint64_t fake_time(void* c) { return ((Fake*)c)->clock; }
static void fake_free(Fake* f) { for (int i = 0; i < 4; ++i) free(f->slots[i].data); }

static BB10ClipboardBackend backend_for(Fake* f)
{
    BB10ClipboardBackend b = { f, fake_set, fake_get, fake_empty, fake_present, fake_time };
    return b;
}

static void test_publish_and_no_reimport(void)
{
    Fake f; memset(&f, 0, sizeof(f));
    BB10ClipboardBackend b = backend_for(&f);
    BB10Clipboard c; bb10_clipboard_init(&c, &b);
    const char* text = "复制 ABC \xF0\x9F\x98\x80";
    const char* html = "<b>复制</b>";
    CHECK(bb10_clipboard_publish(&c, text, strlen(text), html, strlen(html), "https://example.com/"));
    Slot* s = find(&f, "text/plain", 0);
    CHECK(s && s->size == strlen(text) && !memcmp(s->data, text, s->size)); /* no NUL written */
    CHECK(find(&f, "text/html", 0) && find(&f, "text/url", 0));
    const char* formats[4];
    CHECK(bb10_clipboard_poll_formats(&c, formats, 4) == -1); /* own write is not "external" */
    fake_free(&f);
}

static void test_external_change_and_read(void)
{
    Fake f; memset(&f, 0, sizeof(f));
    BB10ClipboardBackend b = backend_for(&f);
    BB10Clipboard c; bb10_clipboard_init(&c, &b);
    const char* formats[4];
    CHECK(bb10_clipboard_poll_formats(&c, formats, 4) == 0); /* first check: empty clipboard */
    CHECK(bb10_clipboard_poll_formats(&c, formats, 4) == -1);
    /* Another app copies text with a trailing NUL. */
    fake_set(&f, "text/plain", 6, "hello\0");
    int n = bb10_clipboard_poll_formats(&c, formats, 4);
    CHECK(n == 2 && !strcmp(formats[0], "text/plain") && !strcmp(formats[1], "text/plain;charset=utf-8"));
    char* data = NULL; size_t length = 99;
    CHECK(bb10_clipboard_read(&c, "text/plain;charset=utf-8", &data, &length));
    CHECK(data && length == 5 && !strcmp(data, "hello"));
    free(data);
    CHECK(!bb10_clipboard_read(&c, "text/html", &data, &length) && !data && length == 0);
    CHECK(!bb10_clipboard_read(&c, "image/png", &data, &length));
    fake_set(&f, "text/html", 7, "<i>x</i>");
    n = bb10_clipboard_poll_formats(&c, formats, 4);
    CHECK(n == 3 && !strcmp(formats[2], "text/html"));
    fake_free(&f);
}

static void test_rejects_bad_payloads(void)
{
    Fake f; memset(&f, 0, sizeof(f));
    BB10ClipboardBackend b = backend_for(&f);
    BB10Clipboard c; bb10_clipboard_init(&c, &b);
    const char bad[] = "a\xC3\x28";
    CHECK(!bb10_clipboard_publish(&c, bad, sizeof(bad) - 1, NULL, 0, NULL));
    CHECK(!bb10_clipboard_publish(&c, "", 0, NULL, 0, NULL));
    CHECK(!bb10_clipboard_publish(&c, NULL, 3, NULL, 0, NULL));
    CHECK(!bb10_clipboard_publish(&c, "ok", 2, bad, sizeof(bad) - 1, NULL));
    fake_set(&f, "text/plain", sizeof(bad) - 1, bad);
    char* data = NULL; size_t length = 0;
    CHECK(!bb10_clipboard_read(&c, "text/plain", &data, &length) && !data);
    fake_set(&f, "text/plain", 1, "");
    CHECK(!bb10_clipboard_read(&c, "text/plain", &data, &length)); /* only a NUL */
    /* Invalid URL is dropped, text still published. */
    CHECK(bb10_clipboard_publish(&c, "ok", 2, NULL, 0, bad));
    CHECK(!find(&f, "text/url", 0));
    fake_free(&f);
}

static void test_system_failure(void)
{
    Fake f; memset(&f, 0, sizeof(f));
    f.fail_type = "text/html";
    BB10ClipboardBackend b = backend_for(&f);
    BB10Clipboard c; bb10_clipboard_init(&c, &b);
    CHECK(!bb10_clipboard_publish(&c, "t", 1, "<p>h</p>", 8, NULL));
    BB10ClipboardBackend broken = b; broken.get = NULL;
    BB10Clipboard d; bb10_clipboard_init(&d, &broken);
    const char* formats[4];
    CHECK(!bb10_clipboard_publish(&d, "t", 1, NULL, 0, NULL));
    CHECK(bb10_clipboard_poll_formats(&d, formats, 4) == -1);
    CHECK(bb10_clipboard_poll_formats(&c, formats, 2) == -1); /* capacity too small */
    CHECK(bb10_clipboard_system_type(NULL) == NULL);
    fake_free(&f);
}

int main(void)
{
    test_publish_and_no_reimport();
    test_external_change_and_read();
    test_rejects_bad_payloads();
    test_system_failure();
    if (failures) { fprintf(stderr, "%d failure(s)\n", failures); return EXIT_FAILURE; }
    puts("PASS clipboard bridge host test");
    return EXIT_SUCCESS;
}
