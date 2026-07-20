#define _POSIX_C_SOURCE 200809L
#include "alert.h"
#include <curl/curl.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    const char *data;
    size_t offset;
} mail_reader;
static size_t read_mail(char *buffer, size_t size, size_t count, void *context) {
    mail_reader *reader = context;
    size_t available = strlen(reader->data) - reader->offset;
    size_t capacity = size * count;
    if (available > capacity)
        available = capacity;
    memcpy(buffer, reader->data + reader->offset, available);
    reader->offset += available;
    return available;
}
static int send_alert(int gate_number, time_t now) {
    char date[80], id[100], message[1024];
    struct tm utc;
    if (!gmtime_r(&now, &utc) || !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S +0000", &utc))
        return -1;
    if (snprintf(id, sizeof id, "<gate-%d-%ld@hub.venue.lan>", gate_number, (long)now) < 0)
        return -1;
    int n = snprintf(message, sizeof message,
                     "From: Gatepost Hub <alerts@elsworne.example>\r\n"
                     "To: Venue Manager <manager@elsworne.example>\r\n"
                     "Date: %s\r\nMessage-ID: %s\r\n"
                     "Subject: =?UTF-8?B?6Ze45py656a757q/?=\r\n"
                     "MIME-Version: 1.0\r\nContent-Type: text/plain; charset=UTF-8\r\n"
                     "Content-Transfer-Encoding: 8bit\r\n\r\n"
                     "Gate %d has stopped reporting for at least 10 seconds.\r\n",
                     date, id, gate_number);
    if (n < 0 || (size_t)n >= sizeof message)
        return -1;
    CURL *curl = curl_easy_init();
    if (!curl)
        return -1;
    struct curl_slist *recipients = curl_slist_append(NULL, "manager@elsworne.example");
    if (!recipients) {
        curl_easy_cleanup(curl);
        return -1;
    }
    mail_reader reader = {.data = message};
    curl_easy_setopt(curl, CURLOPT_URL, "smtp://mail.venue.lan:587");
    curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_CAINFO, "/src/lab/tls/test-cert.pem");
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, "alerts@elsworne.example");
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_mail);
    curl_easy_setopt(curl, CURLOPT_READDATA, &reader);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    CURLcode result = curl_easy_perform(curl);
    if (result != CURLE_OK)
        fprintf(stderr, "alert SMTP: %s\n", curl_easy_strerror(result));
    else
        fprintf(stderr, "alert sent gate=%d message-id=%s\n", gate_number, id);
    curl_slist_free_all(recipients);
    curl_easy_cleanup(curl);
    return result == CURLE_OK ? 0 : -1;
}
static void *watch_loop(void *context) {
    gate_watch *watch = context;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
        return NULL;
    for (;;) {
        sleep(1);
        time_t now = time(NULL);
        if (now == (time_t)-1)
            continue;
        for (int i = 0; i < 2; ++i) {
            if (pthread_mutex_lock(&watch->lock) != 0)
                return NULL;
            int overdue = now - watch->seen[i] >= 10 && !watch->alerted[i];
            if (overdue)
                watch->alerted[i] = 1;
            if (pthread_mutex_unlock(&watch->lock) != 0)
                return NULL;
            if (overdue && send_alert(i + 1, now) != 0) {
                if (pthread_mutex_lock(&watch->lock) != 0)
                    return NULL;
                watch->alerted[i] = 0;
                if (pthread_mutex_unlock(&watch->lock) != 0)
                    return NULL;
            }
        }
    }
}
int gate_watch_start(gate_watch *watch) {
    if (pthread_mutex_init(&watch->lock, NULL) != 0)
        return -1;
    watch->seen[0] = watch->seen[1] = time(NULL);
    watch->alerted[0] = watch->alerted[1] = 0;
    pthread_t thread;
    int rc = pthread_create(&thread, NULL, watch_loop, watch);
    if (rc) {
        errno = rc;
        return -1;
    }
    rc = pthread_detach(thread);
    if (rc) {
        errno = rc;
        return -1;
    }
    return 0;
}
void gate_watch_seen(gate_watch *watch, int gate_index) {
    if (gate_index < 0 || gate_index > 1)
        return;
    if (pthread_mutex_lock(&watch->lock) != 0)
        return;
    watch->seen[gate_index] = time(NULL);
    watch->alerted[gate_index] = 0;
    (void)pthread_mutex_unlock(&watch->lock);
}
