#define _POSIX_C_SOURCE 200809L
#include "alert.h"
#include "../libgate/durable.h"
#include "../libgate/log.h"
#include <curl/curl.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    const char *data;
    size_t offset;
} mail_reader;
static size_t read_mail(char *buffer, size_t size, size_t count, void *context) {
    mail_reader *reader = context;
    size_t capacity = size * count;
    size_t available = strlen(reader->data) - reader->offset;
    if (available > capacity)
        available = capacity;
    // The curl callback transfers raw bytes; no terminator belongs in this chunk.
    // NOLINTNEXTLINE(bugprone-not-null-terminated-result)
    memcpy(buffer, reader->data + reader->offset, available);
    reader->offset += available;
    return available;
}
static int valid_id(const char *id) {
    size_t n = strlen(id);
    if (!n || n >= GATE_ID_SIZE)
        return 0;
    for (const unsigned char *p = (const unsigned char *)id; *p; ++p)
        if ((*p < 'a' || *p > 'z') && (*p < 'A' || *p > 'Z') && (*p < '0' || *p > '9') &&
            *p != '-' && *p != '_')
            return 0;
    return 1;
}
static int copy_value(char *dest, size_t size, const char *value) {
    size_t length = strlen(value);
    if (!length || length >= size || strchr(value, '\r'))
        return -1;
    memcpy(dest, value, length + 1);
    return 0;
}
static int read_secret(gate_watch *watch, const char *path) {
    FILE *file = fopen(path, "r");
    if (!file)
        return -1;
    int failed = !fgets(watch->smtp_password, sizeof watch->smtp_password, file);
    if (fclose(file) != 0)
        failed = 1;
    watch->smtp_password[strcspn(watch->smtp_password, "\r\n")] = '\0';
    return failed || !watch->smtp_password[0] ? -1 : 0;
}
static int load_config(gate_watch *watch, const char *path) {
    FILE *file = fopen(path, "r");
    if (!file)
        return -1;
    char line[512], secret_path[256] = {0};
    watch->alert_after_seconds = 10;
    int failed = 0;
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') && !feof(file)) {
            failed = 1;
            break;
        }
        line[strcspn(line, "\r\n")] = '\0';
        if (!line[0] || line[0] == '#')
            continue;
        char *equal = strchr(line, '=');
        if (!equal) {
            failed = 1;
            break;
        }
        *equal++ = '\0';
        char *dest = NULL;
        size_t size = 0;
#define FIELD(key, member)                                                                         \
    if (!strcmp(line, key)) {                                                                      \
        dest = watch->member;                                                                      \
        size = sizeof watch->member;                                                               \
    }
        FIELD("smtp_url", smtp_url)
        else FIELD("smtp_ca", smtp_ca) else FIELD("smtp_from", smtp_from) else FIELD(
            "smtp_to",
            smtp_to) else FIELD("smtp_user",
                                smtp_user) else FIELD("state_file",
                                                      state_file) else if (!strcmp(line,
                                                                                   "smtp_password_"
                                                                                   "file")) {
            dest = secret_path;
            size = sizeof secret_path;
        }
        else if (!strcmp(line, "alert_after_seconds")) {
            char *end = NULL;
            long value = strtol(equal, &end, 10);
            if (!end || *end || value < 1 || value > 3600)
                failed = 1;
            else
                watch->alert_after_seconds = (int)value;
            continue;
        }
        else {
            failed = 1;
            break;
        }
#undef FIELD
        if (copy_value(dest, size, equal) != 0) {
            failed = 1;
            break;
        }
    }
    if (ferror(file) || fclose(file) != 0)
        failed = 1;
    if (!watch->smtp_url[0] || !watch->smtp_ca[0] || !watch->smtp_from[0] || !watch->smtp_to[0] ||
        !watch->state_file[0] || (secret_path[0] && read_secret(watch, secret_path) != 0) ||
        (watch->smtp_user[0] && !watch->smtp_password[0]))
        failed = 1;
    return failed ? -1 : 0;
}
static int save_state(gate_watch *watch) {
    char temp[300];
    int n = snprintf(temp, sizeof temp, "%s.tmp", watch->state_file);
    if (n < 0 || (size_t)n >= sizeof temp)
        return -1;
    int fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        return -1;
    FILE *file = fdopen(fd, "w");
    if (!file) {
        (void)close(fd);
        return -1;
    }
    int failed = 0;
    for (size_t i = 0; i < watch->count; ++i) {
        gate_alert_entry *gate = &watch->gates[i];
        if (fprintf(file, "%s %lld %lld %d\n", gate->id, (long long)gate->seen,
                    (long long)gate->incident, gate->sent) < 0)
            failed = 1;
    }
    if (fflush(file) != 0 || fsync(fd) != 0)
        failed = 1;
    if (fclose(file) != 0)
        failed = 1;
    if (!failed && rename(temp, watch->state_file) != 0)
        failed = 1;
    if (failed)
        (void)unlink(temp);
    else if (gate_sync_parent(watch->state_file) != 0)
        failed = 1;
    return failed ? -1 : 0;
}
static int load_state(gate_watch *watch) {
    FILE *file = fopen(watch->state_file, "r");
    if (!file)
        return errno == ENOENT ? 0 : -1;
    char id[GATE_ID_SIZE];
    long long seen, incident;
    int sent;
    while (fscanf(file, "%31s %lld %lld %d", id, &seen, &incident, &sent) == 4) {
        if (watch->count == GATE_WATCH_LIMIT || !valid_id(id) || (sent != 0 && sent != 1)) {
            (void)fclose(file);
            return -1;
        }
        gate_alert_entry *gate = &watch->gates[watch->count++];
        memcpy(gate->id, id, strlen(id) + 1);
        gate->seen = (time_t)seen;
        gate->incident = (time_t)incident;
        gate->sent = sent;
    }
    int failed = ferror(file) || !feof(file);
    if (fclose(file) != 0)
        failed = 1;
    return failed ? -1 : 0;
}
static int send_alert(gate_watch *watch, const gate_alert_entry *gate, time_t now) {
    char date[80], message_id[160], message[1024];
    struct tm utc;
    if (!gmtime_r(&now, &utc) || !strftime(date, sizeof date, "%a, %d %b %Y %H:%M:%S +0000", &utc))
        return -1;
    int n = snprintf(message_id, sizeof message_id, "<gate-%s-%lld@hub.venue.lan>", gate->id,
                     (long long)gate->incident);
    if (n < 0 || (size_t)n >= sizeof message_id)
        return -1;
    n = snprintf(message, sizeof message,
                 "From: <%s>\r\nTo: <%s>\r\nDate: %s\r\nMessage-ID: %s\r\n"
                 "Subject: Gate %s offline\r\nMIME-Version: 1.0\r\n"
                 "Content-Type: text/plain; charset=UTF-8\r\n"
                 "Content-Transfer-Encoding: 8bit\r\n\r\n"
                 "Gate %s has stopped reporting for at least %d seconds.\r\n",
                 watch->smtp_from, watch->smtp_to, date, message_id, gate->id, gate->id,
                 watch->alert_after_seconds);
    if (n < 0 || (size_t)n >= sizeof message)
        return -1;
    CURL *curl = curl_easy_init();
    if (!curl)
        return -1;
    struct curl_slist *recipients = curl_slist_append(NULL, watch->smtp_to);
    if (!recipients) {
        curl_easy_cleanup(curl);
        return -1;
    }
    mail_reader reader = {.data = message};
    curl_easy_setopt(curl, CURLOPT_URL, watch->smtp_url);
    curl_easy_setopt(curl, CURLOPT_USE_SSL, CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_CAINFO, watch->smtp_ca);
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, watch->smtp_from);
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);
    if (watch->smtp_user[0]) {
        curl_easy_setopt(curl, CURLOPT_USERNAME, watch->smtp_user);
        curl_easy_setopt(curl, CURLOPT_PASSWORD, watch->smtp_password);
    }
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_mail);
    curl_easy_setopt(curl, CURLOPT_READDATA, &reader);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
    CURLcode result = curl_easy_perform(curl);
    curl_slist_free_all(recipients);
    curl_easy_cleanup(curl);
    return result == CURLE_OK ? 0 : -1;
}
static void *watch_loop(void *context) {
    gate_watch *watch = context;
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        gate_log("ERROR", "mail_alert", "state=failed reason=curl_init");
        return NULL;
    }
    for (;;) {
        sleep(1);
        time_t now = time(NULL);
        if (now == (time_t)-1 || pthread_mutex_lock(&watch->lock) != 0)
            continue;
        for (size_t i = 0; i < watch->count; ++i) {
            gate_alert_entry *gate = &watch->gates[i];
            if (now - gate->seen < watch->alert_after_seconds || gate->sent || gate->sending)
                continue;
            if (!gate->incident) {
                gate->incident = now;
                if (save_state(watch) != 0) {
                    if (!watch->state_failed)
                        gate_log("ERROR", "mail_state", "state=failed");
                    watch->state_failed = 1;
                    gate->incident = 0;
                    continue;
                }
                if (watch->state_failed)
                    gate_log("INFO", "mail_state", "state=recovered");
                watch->state_failed = 0;
            }
            gate_alert_entry snapshot = *gate;
            gate->sending = 1;
            (void)pthread_mutex_unlock(&watch->lock);
            int submitted = send_alert(watch, &snapshot, now) == 0;
            if (pthread_mutex_lock(&watch->lock) != 0)
                return NULL;
            if (gate->incident == snapshot.incident && !submitted && !gate->smtp_failed) {
                gate_log("ERROR", "mail_alert", "gate=%s state=failed reason=submit", gate->id);
                gate->smtp_failed = 1;
            }
            if (gate->incident == snapshot.incident && submitted) {
                gate->smtp_failed = 0;
                gate->sent = 1;
                if (save_state(watch) != 0) {
                    if (!watch->state_failed)
                        gate_log("ERROR", "mail_state", "state=failed");
                    watch->state_failed = 1;
                    gate->sent = 0;
                } else {
                    gate_log("INFO", "mail_alert", "gate=%s state=sent incident=%lld", gate->id,
                             (long long)gate->incident);
                    if (watch->state_failed)
                        gate_log("INFO", "mail_state", "state=recovered");
                    watch->state_failed = 0;
                }
            }
            gate->sending = 0;
        }
        (void)pthread_mutex_unlock(&watch->lock);
    }
}
int gate_watch_start(gate_watch *watch, const char *config_path) {
    memset(watch, 0, sizeof *watch);
    if (pthread_mutex_init(&watch->lock, NULL) != 0)
        return -1;
    if (load_config(watch, config_path ? config_path : "/etc/gatepost/hub.conf") != 0 ||
        load_state(watch) != 0)
        return -1;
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
int gate_watch_seen(gate_watch *watch, const char *gate_id) {
    if (!valid_id(gate_id) || pthread_mutex_lock(&watch->lock) != 0)
        return -1;
    gate_alert_entry *gate = NULL;
    for (size_t i = 0; i < watch->count; ++i)
        if (!strcmp(watch->gates[i].id, gate_id)) {
            gate = &watch->gates[i];
            break;
        }
    if (!gate) {
        if (watch->count == GATE_WATCH_LIMIT) {
            (void)pthread_mutex_unlock(&watch->lock);
            return -1;
        }
        gate = &watch->gates[watch->count++];
        memcpy(gate->id, gate_id, strlen(gate_id) + 1);
    }
    gate->seen = time(NULL);
    gate->incident = 0;
    gate->sent = 0;
    gate->smtp_failed = 0;
    int result = save_state(watch);
    if (result != 0 && !watch->state_failed)
        gate_log("ERROR", "mail_state", "state=failed");
    if (result == 0 && watch->state_failed)
        gate_log("INFO", "mail_state", "state=recovered");
    watch->state_failed = result != 0;
    (void)pthread_mutex_unlock(&watch->lock);
    return result;
}
