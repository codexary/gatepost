# Durable write review, 2026-08-31

- Run by: Noah Williams
- Commit: `911304b8752d69219178eab4b083af6a438952ca` (`fix(admission): sync new logs and deduplicate durable reports`)
- Commands, from the repository root: `git grep -n -E 'fopen\(|mkstemp|O_TRUNC|O_APPEND|O_CREAT|rename\(|link\(' -- gated gate-hub libgate tools`
- Output: the output of the `git grep`, preceded by the command line as it was typed.

The output lines are shown as printed.
输出各行照原样列出。

```text
$ git grep -n -E 'fopen\(|mkstemp|O_TRUNC|O_APPEND|O_CREAT|rename\(|link\(' -- gated gate-hub libgate tools
gate-hub/alert.c:49:    FILE *file = fopen(path, "r");
gate-hub/alert.c:59:    FILE *file = fopen(path, "r");
gate-hub/alert.c:129:    int fd = open(temp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
gate-hub/alert.c:148:    if (!failed && rename(temp, watch->state_file) != 0)
gate-hub/alert.c:151:        (void)unlink(temp);
gate-hub/alert.c:155:    FILE *file = fopen(watch->state_file, "r");
gate-hub/reports.c:71:    FILE *file = fopen(path, "r");
gate-hub/reports.c:92:    FILE *file = fopen(path, "r");
gate-hub/reports.c:150:    int fd = open(reports->path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
gate-hub/status.c:109:    FILE *file = fopen(ticket_path, "rb");
gate-hub/status.c:205:    FILE *file = fopen(ticket_path, "rb");
gate-hub/sync.c:27:    FILE *file = fopen(path, "w");
gate-hub/sync.c:38:    FILE *file = fopen(path, "rb");
gate-hub/sync.c:82:        state->file = fopen(state->part_path, "wb");
gate-hub/sync.c:125:    FILE *meta = fopen(etag_path, "r");
gate-hub/sync.c:160:        state.file = fopen(part, offset ? "ab" : "wb");
gate-hub/sync.c:191:            unlink(part);
gate-hub/sync.c:197:            if (rename(part, output) != 0)
gate-hub/sync.c:210:            FILE *sink = fopen("/dev/null", "wb");
gated/main.c:59:    int fd = mkstemp(temporary);
gated/main.c:64:            unlink(temporary);
gated/main.c:80:    if (!failed && rename(temporary, destination) != 0)
gated/main.c:83:        (void)unlink(temporary);
gated/main.c:435:    FILE *log = log_path ? fopen(log_path, "a") : NULL;
gated/main.c:458:    int sync_fd = mkstemp(sync_path);
gated/main.c:721:    if (unlink(sync_path) != 0)
gated/offline.c:57:    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_APPEND | O_CLOEXEC, 0600);
gated/offline.c:61:        fd = open(path, O_WRONLY | O_APPEND | O_CLOEXEC);
gated/offline.c:95:    FILE *file = fopen(path, "r");
gated/offline.c:117:    FILE *file = fopen(path, "r");
gated/ticket_sync.c:57:    FILE *source = fopen(path, "rb");
gated/ticket_sync.c:93:    FILE *meta = fopen(meta_path, "r");
gated/ticket_sync.c:109:            if (unlink(meta_path) != 0 && errno != ENOENT)
gated/ticket_sync.c:113:    int fd = mkstemp(temporary);
gated/ticket_sync.c:119:        unlink(temporary);
gated/ticket_sync.c:125:        unlink(temporary);
gated/ticket_sync.c:155:        unlink(temporary);
gated/ticket_sync.c:176:    int meta_fd = mkstemp(meta_temp);
gated/ticket_sync.c:182:        unlink(meta_temp);
gated/ticket_sync.c:189:        unlink(meta_temp);
gated/ticket_sync.c:194:        int backup_fd = mkstemp(backup);
gated/ticket_sync.c:196:            unlink(meta_temp);
gated/ticket_sync.c:200:        unlink(backup);
gated/ticket_sync.c:201:        if (link(path, backup) != 0) {
gated/ticket_sync.c:202:            unlink(meta_temp);
gated/ticket_sync.c:206:    if (rename(temporary, path) != 0) {
gated/ticket_sync.c:207:        unlink(backup);
gated/ticket_sync.c:208:        unlink(meta_temp);
gated/ticket_sync.c:216:    if (rename_fault || rename(meta_temp, meta_path) != 0) {
gated/ticket_sync.c:217:        int restored = had_old ? rename(backup, path) : unlink(path);
gated/ticket_sync.c:220:        unlink(backup);
gated/ticket_sync.c:221:        unlink(meta_temp);
gated/ticket_sync.c:225:        unlink(backup);
gated/ticket_sync.c:232:    unlink(temporary);
libgate/tickets.c:26:    FILE *file = fopen(path, "rb");
tools/memory_churn.c:12:    FILE *f = fopen("/proc/self/status", "r");
tools/memory_churn.c:27:    FILE *f = fopen(path, "w");
tools/memory_churn.c:51:    int fd = mkstemp(path);
```
