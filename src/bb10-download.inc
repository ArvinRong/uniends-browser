#include "bb10-download.h"
#include <wpe/WebKitDownload.h>
#include <wpe/WebKitURIResponse.h>
#include <wpe/WebKitResponsePolicyDecision.h>
#include <limits.h>
#include <stdlib.h>
#include <unistd.h>

typedef struct {
    char *id;
    char *name;
    char *path;
    gboolean ephemeral;
    gboolean failed;
} BB10Download;

static BB10DownloadCallback download_observer;
static void *download_observer_data;
/* The next response may request the same name before the first file exists. */
static GHashTable *download_paths;

BB10_RESEARCH_API void bb10_browser_set_download_observer(BB10DownloadCallback callback, void *data)
{
    download_observer = callback;
    download_observer_data = data;
}

static void report_download(WebKitDownload *download, BB10Download *entry, BB10DownloadEvent event)
{
    WebKitURIResponse *response = webkit_download_get_response(download);
    if (download_observer)
        download_observer(download_observer_data, entry->id, event, entry->name, entry->path,
            response ? webkit_uri_response_get_mime_type(response) : NULL, entry->ephemeral);
}

static void free_download(gpointer data)
{
    BB10Download *entry = data;
    if (entry->path)
        g_hash_table_remove(download_paths, entry->path);
    g_free(entry->id);
    g_free(entry->name);
    g_free(entry->path);
    g_free(entry);
}

static char *download_filename(const char *suggested)
{
    char *name = g_utf8_make_valid(suggested && *suggested ? suggested : "download", -1);
    /* The shared directory can also be mounted on a desktop computer. */
    for (char *c = name; *c; ++c) {
        if ((guchar)*c < 32 || *c == 127 || strchr("/\\:*?\"<>|", *c))
            *c = '_';
    }
    g_strstrip(name);
    if (!*name || name[0] == '.') {
        char *safe = g_strconcat("download", name, (char *)NULL);
        g_free(name);
        name = safe;
    }
    /* Leave room for numbered duplicates and WebKit's temporary extension. */
    if (strlen(name) > 190) {
        char *cut = name + 190;
        while ((*cut & 0xc0) == 0x80) --cut;
        *cut = 0;
    }
    return name;
}

static gboolean download_destination(WebKitDownload *download, const char *suggested, gpointer data)
{
    BB10Download *entry = data;
    const char *sandbox = g_getenv("SANDBOX");
    char *shared = sandbox ? g_build_filename(sandbox, "shared", "downloads", (char *)NULL) : NULL;
    /* The system viewer needs a path resolvable outside our sandbox. */
    char directory[PATH_MAX];
    entry->name = download_filename(suggested);
    if (!shared || !realpath(shared, directory) || access(directory, W_OK) != 0) {
        g_free(shared);
        webkit_download_cancel(download);
        return TRUE;
    }
    g_free(shared);
    const char *extension = strrchr(entry->name, '.');
    char *stem = extension ? g_strndup(entry->name, extension - entry->name) : g_strdup(entry->name);
    for (unsigned suffix = 0; suffix < 10000; ++suffix) {
        char *name = suffix ? g_strdup_printf("%s (%u)%s", stem, suffix, extension ? extension : "")
                            : g_strdup(entry->name);
        char *path = g_build_filename(directory, name, (char *)NULL);
        if (!g_file_test(path, G_FILE_TEST_EXISTS | G_FILE_TEST_IS_SYMLINK)
            && !g_hash_table_contains(download_paths, path)) {
            entry->path = path;
            g_free(entry->name);
            entry->name = name;
            g_hash_table_add(download_paths, path);
            break;
        }
        g_free(path);
        g_free(name);
    }
    g_free(stem);
    if (!entry->path) {
        webkit_download_cancel(download);
        return TRUE;
    }
    webkit_download_set_allow_overwrite(download, FALSE);
    report_download(download, entry, BB10_DOWNLOAD_DESTINATION);
    webkit_download_set_destination(download, entry->path);
    return TRUE;
}

static void download_failed(WebKitDownload *download, GError *error, gpointer data)
{
    (void)error;
    BB10Download *entry = data;
    entry->failed = TRUE;
    report_download(download, entry, BB10_DOWNLOAD_FAILED);
}

static void download_finished(WebKitDownload *download, gpointer data)
{
    BB10Download *entry = data;
    /* WebKit also emits finished after a failure. */
    if (!entry->failed)
        report_download(download, entry, BB10_DOWNLOAD_FINISHED);
}

static void download_started(WebKitNetworkSession *session, WebKitDownload *download, gpointer unused)
{
    (void)unused;
    if (!download_observer)
        return;
    BB10Download *entry = g_new0(BB10Download, 1);
    entry->id = g_uuid_string_random();
    entry->ephemeral = webkit_network_session_is_ephemeral(session);
    g_object_set_data_full(G_OBJECT(download), "bb10-download", entry, free_download);
    g_signal_connect(download, "decide-destination", G_CALLBACK(download_destination), entry);
    g_signal_connect(download, "failed", G_CALLBACK(download_failed), entry);
    g_signal_connect(download, "finished", G_CALLBACK(download_finished), entry);
    report_download(download, entry, BB10_DOWNLOAD_STARTED);
}

static void observe_session_downloads(WebKitWebView *view)
{
    WebKitNetworkSession *session = webkit_web_view_get_network_session(view);
    if (!download_observer || !session || g_object_get_data(G_OBJECT(session), "bb10-download-observer"))
        return;
    if (!download_paths)
        download_paths = g_hash_table_new(g_str_hash, g_str_equal);
    g_signal_connect(session, "download-started", G_CALLBACK(download_started), NULL);
    g_object_set_data(G_OBJECT(session), "bb10-download-observer", GINT_TO_POINTER(1));
}
