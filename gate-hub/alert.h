#ifndef GATE_ALERT_H
#define GATE_ALERT_H
#include <pthread.h>
#include <time.h>

enum { GATE_WATCH_LIMIT = 32, GATE_ID_SIZE = 32 };
typedef struct {
    char id[GATE_ID_SIZE];
    time_t seen;
    time_t incident;
    int sent;
    int sending;
    int smtp_failed;
} gate_alert_entry;
typedef struct {
    pthread_mutex_t lock;
    gate_alert_entry gates[GATE_WATCH_LIMIT];
    size_t count;
    char smtp_url[256], smtp_ca[256], smtp_from[128], smtp_to[128];
    char smtp_user[128], smtp_password[128], state_file[256];
    int alert_after_seconds;
    int state_failed;
} gate_watch;
int gate_watch_start(gate_watch *watch, const char *config_path);
int gate_watch_seen(gate_watch *watch, const char *gate_id);
#endif
