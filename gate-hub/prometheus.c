#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "prometheus.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Gate IDs are bounded to keep the status endpoint's cardinality predictable. */
enum { GATES = 64, RESULTS = 4, BUCKETS = 7, HTTP_STATUSES = 10, TLS_REASONS = 8 };
static const char *result_names[RESULTS] = {"accept", "reject_used", "reject_unknown", "error"};
static const char *tls_reasons[TLS_REASONS] = {"certificate_expired",
                                               "certificate_not_yet_valid",
                                               "certificate_untrusted",
                                               "certificate_invalid",
                                               "no_certificate",
                                               "rejected_by_peer",
                                               "protocol",
                                               "timeout"};
static const double bucket_limits[BUCKETS] = {.001, .005, .01, .025, .05, .1, .3};
typedef struct {
    char name[64];
    unsigned long long scans[RESULTS];
    unsigned long long buckets[BUCKETS];
    unsigned long long observations;
    double duration_sum;
    unsigned connected;
    time_t last_stats;
    char list_hex[65];
    unsigned confirmed_age;
    time_t list_reported_at;
    int list_state; /* 0 unknown, 1 none, 2 installed */
    int list_reported;
    int list_has_age;
    int invalid_logged;
} gate_record;
static struct {
    pthread_mutex_t lock;
    gate_record gates[GATES];
    size_t count;
    size_t queue_depth;
    unsigned long long sync_ok, sync_error;
    unsigned long long http_tickets[HTTP_STATUSES], http_health[HTTP_STATUSES];
    unsigned long long http_other[HTTP_STATUSES];
    unsigned long long http_tickets_incomplete;
    unsigned long long tls_failures[2][TLS_REASONS];
    unsigned long long status_queue_full;
} data = {.lock = PTHREAD_MUTEX_INITIALIZER};

static gate_record *find_gate(const char *name, int fold_when_full) {
    if (!name || !*name)
        name = "unknown";
    char safe[64];
    size_t n = 0;
    for (; name[n] && n + 1 < sizeof safe; ++n) {
        char ch = name[n];
        safe[n] = (char)((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                                 (ch >= '0' && ch <= '9') || ch == '_' || ch == '-'
                             ? ch
                             : '_');
    }
    safe[n] = 0;
    for (size_t i = 0; i < data.count; ++i)
        if (strcmp(data.gates[i].name, safe) == 0)
            return &data.gates[i];
    if (data.count == GATES)
        return fold_when_full ? &data.gates[0] : NULL;
    gate_record *gate = &data.gates[data.count++];
    memcpy(gate->name, safe, n + 1);
    return gate;
}

static gate_record *get_gate(const char *name) { return find_gate(name, 1); }

void prometheus_scan(const char *name, const char *result, double seconds) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    gate_record *gate = get_gate(name);
    size_t index = RESULTS - 1;
    for (size_t i = 0; i < RESULTS; ++i)
        if (strcmp(result, result_names[i]) == 0)
            index = i;
    ++gate->scans[index];
    if (seconds < 0)
        seconds = 0;
    for (size_t i = 0; i < BUCKETS; ++i)
        if (seconds <= bucket_limits[i])
            ++gate->buckets[i];
    ++gate->observations;
    gate->duration_sum += seconds;
    (void)pthread_mutex_unlock(&data.lock);
}
void prometheus_connection(const char *name, int delta) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    gate_record *gate = get_gate(name);
    if (delta > 0)
        ++gate->connected;
    else if (gate->connected)
        --gate->connected;
    (void)pthread_mutex_unlock(&data.lock);
}
void prometheus_stats(const char *name) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    get_gate(name)->last_stats = time(NULL);
    (void)pthread_mutex_unlock(&data.lock);
}
int prometheus_gate_list(const char *name, const char *hex, int has_age, unsigned age, int valid) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return 0;
    gate_record *gate = find_gate(name, 0);
    int warn = 0;
    if (gate) {
        if (!valid) {
            warn = !gate->invalid_logged;
            gate->invalid_logged = 1;
        } else
            gate->invalid_logged = 0;
        gate->list_state = hex ? (strcmp(hex, "none") == 0 ? 1 : 2) : 0;
        gate->list_reported = 1;
        gate->list_has_age = gate->list_state == 2 && has_age;
        gate->confirmed_age = age;
        gate->list_reported_at = time(NULL);
        if (gate->list_state == 2)
            memcpy(gate->list_hex, hex, sizeof gate->list_hex);
    }
    (void)pthread_mutex_unlock(&data.lock);
    return warn;
}
void prometheus_queue(size_t depth) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    data.queue_depth = depth;
    (void)pthread_mutex_unlock(&data.lock);
}
void prometheus_sync(int success) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    if (success)
        ++data.sync_ok;
    else
        ++data.sync_error;
    (void)pthread_mutex_unlock(&data.lock);
}
static size_t status_index(int status) {
    switch (status) {
    case 200:
        return 0;
    case 206:
        return 1;
    case 304:
        return 2;
    case 400:
        return 3;
    case 403:
        return 4;
    case 404:
        return 5;
    case 405:
        return 6;
    case 416:
        return 7;
    case 503:
        return 8;
    default:
        return 9;
    }
}
void prometheus_http(const char *route, int status) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    unsigned long long *counts = strcmp(route, "tickets") == 0  ? data.http_tickets
                                 : strcmp(route, "health") == 0 ? data.http_health
                                                                : data.http_other;
    ++counts[status_index(status)];
    (void)pthread_mutex_unlock(&data.lock);
}
void prometheus_http_tickets_incomplete(void) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    ++data.http_tickets_incomplete;
    (void)pthread_mutex_unlock(&data.lock);
}
void prometheus_tls_failure(int status_listener, const char *reason) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    size_t index = TLS_REASONS, protocol = 0;
    for (size_t i = 0; i < TLS_REASONS; ++i) {
        if (strcmp(tls_reasons[i], "protocol") == 0)
            protocol = i;
        if (strcmp(reason, tls_reasons[i]) == 0)
            index = i;
    }
    /* A reason without its own series counts as protocol, so a reason added later is never
       dropped from the total. */
    ++data.tls_failures[status_listener ? 1 : 0][index < TLS_REASONS ? index : protocol];
    (void)pthread_mutex_unlock(&data.lock);
}
void prometheus_status_queue_full(void) {
    if (pthread_mutex_lock(&data.lock) != 0)
        return;
    ++data.status_queue_full;
    (void)pthread_mutex_unlock(&data.lock);
}
int prometheus_render(const char *version, double age, char **body, size_t *length) {
    FILE *out = open_memstream(body, length);
    if (!out)
        return -1;
    if (pthread_mutex_lock(&data.lock) != 0) {
        fclose(out);
        return -1;
    }
    fprintf(out, "# HELP gatepost_scans_total Hub scan decisions.\n"
                 "# TYPE gatepost_scans_total counter\n");
    for (size_t i = 0; i < data.count; ++i)
        for (size_t j = 0; j < RESULTS; ++j)
            fprintf(out, "gatepost_scans_total{gate=\"%s\",result=\"%s\"} %llu\n",
                    data.gates[i].name, result_names[j], data.gates[i].scans[j]);
    fprintf(out, "# HELP gatepost_decision_seconds Hub decision latency.\n"
                 "# TYPE gatepost_decision_seconds histogram\n");
    for (size_t i = 0; i < data.count; ++i) {
        gate_record *gate = &data.gates[i];
        for (size_t j = 0; j < BUCKETS; ++j)
            fprintf(out, "gatepost_decision_seconds_bucket{gate=\"%s\",le=\"%.3g\"} %llu\n",
                    gate->name, bucket_limits[j], gate->buckets[j]);
        fprintf(out, "gatepost_decision_seconds_bucket{gate=\"%s\",le=\"+Inf\"} %llu\n", gate->name,
                gate->observations);
        fprintf(out, "gatepost_decision_seconds_sum{gate=\"%s\"} %.9g\n", gate->name,
                gate->duration_sum);
        fprintf(out, "gatepost_decision_seconds_count{gate=\"%s\"} %llu\n", gate->name,
                gate->observations);
    }
    fprintf(out, "# HELP gatepost_connected_gates Gates with an open hub connection.\n"
                 "# TYPE gatepost_connected_gates gauge\n");
    unsigned connected = 0;
    for (size_t i = 0; i < data.count; ++i) {
        gate_record *gate = &data.gates[i];
        connected += gate->connected > 0;
        fprintf(out, "gatepost_connected_gates{gate=\"%s\"} %u\n", gate->name, gate->connected > 0);
    }
    fprintf(out,
            "# HELP gatepost_connected_gates_count Number of connected gates.\n"
            "# TYPE gatepost_connected_gates_count gauge\n"
            "gatepost_connected_gates_count %u\n",
            connected);
    fprintf(out, "# HELP gatepost_last_stats_age_seconds Seconds since each gate's last STATS.\n"
                 "# TYPE gatepost_last_stats_age_seconds gauge\n");
    time_t now = time(NULL);
    for (size_t i = 0; i < data.count; ++i)
        if (data.gates[i].last_stats)
            fprintf(out, "gatepost_last_stats_age_seconds{gate=\"%s\"} %.0f\n", data.gates[i].name,
                    difftime(now, data.gates[i].last_stats));
    fprintf(out, "# HELP gatepost_gate_list_status Gate list relative to the active hub list.\n"
                 "# TYPE gatepost_gate_list_status gauge\n");
    for (size_t i = 0; i < data.count; ++i) {
        gate_record *gate = &data.gates[i];
        if (!gate->list_reported)
            continue;
        int current = gate->list_state == 2 && strcmp(gate->list_hex, version) == 0;
        int stale = gate->list_state != 0 && !current;
        fprintf(out,
                "gatepost_gate_list_status{gate=\"%s\",status=\"current\"} %d\n"
                "gatepost_gate_list_status{gate=\"%s\",status=\"stale\"} %d\n"
                "gatepost_gate_list_status{gate=\"%s\",status=\"unknown\"} %d\n",
                gate->name, current, gate->name, stale, gate->name, !current && !stale);
    }
    fprintf(
        out,
        "# HELP gatepost_gate_list_confirmed_age_seconds Seconds since gate list confirmation.\n"
        "# TYPE gatepost_gate_list_confirmed_age_seconds gauge\n");
    for (size_t i = 0; i < data.count; ++i) {
        gate_record *gate = &data.gates[i];
        if (gate->list_reported && gate->list_state == 2 && gate->list_has_age) {
            double elapsed = difftime(now, gate->list_reported_at);
            fprintf(out, "gatepost_gate_list_confirmed_age_seconds{gate=\"%s\"} %.0f\n", gate->name,
                    gate->confirmed_age + (elapsed > 0 ? elapsed : 0));
        }
    }
    fprintf(out,
            "# HELP gatepost_ticket_list_info Active hub list SHA-256.\n"
            "# TYPE gatepost_ticket_list_info gauge\n"
            "gatepost_ticket_list_info{version=\"%s\"} 1\n",
            version);
    fprintf(out,
            "# HELP gatepost_ticket_list_age_seconds Seconds since the active list was installed.\n"
            "# TYPE gatepost_ticket_list_age_seconds gauge\n"
            "gatepost_ticket_list_age_seconds %.0f\n",
            age);
    fprintf(out,
            "# HELP gatepost_dc_sync_attempts_total Data-centre sync outcomes.\n"
            "# TYPE gatepost_dc_sync_attempts_total counter\n"
            "gatepost_dc_sync_attempts_total{outcome=\"success\"} %llu\n"
            "gatepost_dc_sync_attempts_total{outcome=\"error\"} %llu\n",
            data.sync_ok, data.sync_error);
    fprintf(out,
            "# HELP gatepost_worker_queue_depth Queued gate connections.\n"
            "# TYPE gatepost_worker_queue_depth gauge\n"
            "gatepost_worker_queue_depth %zu\n",
            data.queue_depth);
    fprintf(out, "# HELP gatepost_http_requests_total HTTP requests by route and status.\n"
                 "# TYPE gatepost_http_requests_total counter\n");
    static const int statuses[] = {200, 206, 304, 400, 403, 404, 405, 416, 503, 500};
    const unsigned long long *routes[] = {data.http_tickets, data.http_health, data.http_other};
    const char *names[] = {"tickets", "health", "other"};
    for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j < HTTP_STATUSES; ++j)
            fprintf(out, "gatepost_http_requests_total{route=\"%s\",status=\"%d\"} %llu\n",
                    names[i], statuses[j], routes[i][j]);
        if (i == 0)
            fprintf(out,
                    "gatepost_http_requests_total{route=\"tickets\",status=\"incomplete\"} %llu\n",
                    data.http_tickets_incomplete);
    }
    fprintf(out, "# HELP gatepost_tls_handshake_failures_total Failed hub TLS handshakes.\n"
                 "# TYPE gatepost_tls_handshake_failures_total counter\n");
    for (size_t listener = 0; listener < 2; ++listener)
        for (size_t reason = 0; reason < TLS_REASONS; ++reason)
            fprintf(out,
                    "gatepost_tls_handshake_failures_total{listener=\"%s\",reason=\"%s\"} %llu\n",
                    listener ? "status" : "gate", tls_reasons[reason],
                    data.tls_failures[listener][reason]);
    fprintf(out,
            "# HELP gatepost_status_queue_full_total TLS status connections refused when the work "
            "queue is full.\n"
            "# TYPE gatepost_status_queue_full_total counter\n"
            "gatepost_status_queue_full_total{listener=\"status\"} %llu\n",
            data.status_queue_full);
    (void)pthread_mutex_unlock(&data.lock);
    if (fclose(out) != 0) {
        free(*body);
        *body = NULL;
        return -1;
    }
    return 0;
}
