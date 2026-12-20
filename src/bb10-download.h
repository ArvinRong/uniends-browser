#ifndef BB10_DOWNLOAD_H
#define BB10_DOWNLOAD_H
typedef enum {
    BB10_DOWNLOAD_STARTED, BB10_DOWNLOAD_DESTINATION,
    BB10_DOWNLOAD_FINISHED, BB10_DOWNLOAD_FAILED
} BB10DownloadEvent;

/* Called on the GLib UI thread. Strings are borrowed for the call. */
typedef void (*BB10DownloadCallback)(void *context, const char *id, int event,
    const char *name, const char *path, const char *mime, int ephemeral);
#endif
