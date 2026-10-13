#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "device.h"
#include "log.h"
#include "tickets.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#ifdef HAVE_GPIOD
#include <gpiod.h>
#endif

static long long now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
        return 0;
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int parse(const char *text, int scanner, device_spec *out) {
    if (!text || !out)
        return -1;
    *out = (device_spec){0};
    if (strcmp(text, scanner ? "stdin" : "stdout") == 0) {
        out->kind = scanner ? DEVICE_STDIN : DEVICE_STDOUT;
        return 0;
    }
    if (strncmp(text, scanner ? "tty:" : "gpio:", scanner ? 4 : 5) == 0) {
        const char *path = text + (scanner ? 4 : 5);
        if (!*path || strlen(path) >= sizeof out->path)
            return -1;
        out->kind = scanner ? DEVICE_TTY : DEVICE_GPIO;
        memcpy(out->path, path, strlen(path) + 1);
        return 0;
    }
    if (strncmp(text, "sim:", 4) != 0)
        return -1;
    const char *host = text + 4;
    const char *colon = strrchr(host, ':');
    if (!colon || colon == host || colon - host >= (ptrdiff_t)sizeof out->host)
        return -1;
    if (memchr(host, ':', (size_t)(colon - host)))
        return -1;
    char *end = NULL;
    errno = 0;
    long port = strtol(colon + 1, &end, 10);
    if (errno || !end || *end || port < 1 || port > 65535)
        return -1;
    memcpy(out->host, host, (size_t)(colon - host));
    out->port = (uint16_t)port;
    out->kind = scanner ? DEVICE_SIM_SCANNER : DEVICE_SIM_OUTPUTS;
    return 0;
}
int device_parse_scanner(const char *text, device_spec *out) { return parse(text, 1, out); }
int device_parse_outputs(const char *text, device_spec *out) { return parse(text, 0, out); }

static int send_line(int fd, const char *line) {
    size_t left = strlen(line);
    while (left) {
        ssize_t n = send(fd, line, left, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR)
            continue;
        if (n < 0 && errno == EAGAIN) {
            struct pollfd wait = {.fd = fd, .events = POLLOUT};
            if (poll(&wait, 1, 200) > 0)
                continue;
        }
        if (n <= 0)
            return -1;
        line += n;
        left -= (size_t)n;
    }
    return 0;
}

static int sim_connect(const device_spec *spec, const char *gate_id, const char *role) {
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM};
    struct addrinfo *addresses = NULL;
    char port[6];
    if (snprintf(port, sizeof port, "%u", spec->port) < 0 ||
        getaddrinfo(spec->host, port, &hints, &addresses) != 0)
        return -1;
    int fd = -1;
    for (struct addrinfo *it = addresses; it; it = it->ai_next) {
        fd = socket(it->ai_family, it->ai_socktype | SOCK_CLOEXEC | SOCK_NONBLOCK, it->ai_protocol);
        if (fd < 0)
            continue;
        int rc = connect(fd, it->ai_addr, it->ai_addrlen);
        if (rc < 0 && errno == EINPROGRESS) {
            struct pollfd wait = {.fd = fd, .events = POLLOUT};
            rc = poll(&wait, 1, 200);
            int error = 0;
            socklen_t length = sizeof error;
            if (rc > 0 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &length) == 0 && !error)
                rc = 0;
            else
                rc = -1;
        }
        if (rc == 0)
            break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(addresses);
    if (fd < 0)
        return -1;
    char hello[256];
    int n = snprintf(hello, sizeof hello, "HELLO %s %s 1\n", gate_id, role);
    if (n < 0 || (size_t)n >= sizeof hello || send_line(fd, hello) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

int device_scanner_open(device_scanner *s, const device_spec *spec, const char *gate_id) {
    *s = (device_scanner){.spec = *spec, .fd = -1, .wake_fd = -1};
    if (!gate_id || !*gate_id || strlen(gate_id) >= sizeof s->gate_id)
        return -1;
    for (const unsigned char *p = (const unsigned char *)gate_id; *p; ++p)
        if (*p <= 32 || *p >= 127)
            return -1;
    memcpy(s->gate_id, gate_id, strlen(gate_id) + 1);
    if (spec->kind == DEVICE_STDIN)
        s->fd = STDIN_FILENO;
    if (spec->kind == DEVICE_TTY) {
        s->fd = open(spec->path, O_RDONLY | O_NOCTTY | O_CLOEXEC);
        if (s->fd < 0)
            return -1;
        struct termios mode;
        if (tcgetattr(s->fd, &mode) != 0) {
            close(s->fd);
            s->fd = -1;
            return -1;
        }
        cfmakeraw(&mode);
        mode.c_cc[VMIN] = 1;
        mode.c_cc[VTIME] = 0;
        if (tcsetattr(s->fd, TCSANOW, &mode) != 0) {
            close(s->fd);
            s->fd = -1;
            return -1;
        }
    }
    return 0;
}
void device_scanner_set_wake_fd(device_scanner *s, int fd) { s->wake_fd = fd; }

static int scanner_connect(device_scanner *s) {
    if (s->fd >= 0)
        return 1;
    if (now_ms() < s->retry_at_ms)
        return 0;
    s->fd = sim_connect(&s->spec, s->gate_id, "scanner");
    if (s->fd < 0) {
        s->retry_at_ms = now_ms() + 1000;
        gate_log("WARN", "device_link", "gate=%s device=scanner state=disconnected", s->gate_id);
    }
    return s->fd >= 0;
}

int device_scanner_next(device_scanner *s, char *barcode, size_t capacity, int timeout_ms) {
    if (s->spec.kind == DEVICE_SIM_SCANNER && !scanner_connect(s)) {
        if (s->wake_fd >= 0) {
            struct pollfd wake = {.fd = s->wake_fd, .events = POLLIN};
            (void)poll(&wake, 1, timeout_ms);
        } else
            (void)poll(NULL, 0, timeout_ms);
        return 0;
    }
    struct pollfd wait[2] = {{.fd = s->fd, .events = POLLIN}, {.fd = s->wake_fd, .events = POLLIN}};
    int ready = poll(wait, s->wake_fd >= 0 ? 2 : 1, timeout_ms);
    if (ready == 0 || (ready < 0 && errno == EINTR))
        return 0;
    if (ready < 0)
        return -2;
    if (s->wake_fd >= 0 && wait[1].revents)
        return 0;
    char byte;
    ssize_t n = read(s->fd, &byte, 1);
    if (n <= 0) {
        if (n < 0 && (errno == EINTR || errno == EAGAIN))
            return 0;
        if (s->spec.kind == DEVICE_SIM_SCANNER) {
            close(s->fd);
            s->fd = -1;
            s->retry_at_ms = now_ms() + 1000;
            s->used = 0;
            s->overflow = 0;
            gate_log("WARN", "device_link", "gate=%s device=scanner state=disconnected",
                     s->gate_id);
            return 0;
        }
        return n == 0 ? -1 : -2;
    }
    if (byte != '\n') {
        /* Reserve the final byte for NUL once LF completes the line. */
        if (s->used < sizeof s->line - 1)
            s->line[s->used++] = byte;
        else
            s->overflow = 1;
        return 0;
    }
    if (s->spec.kind == DEVICE_SIM_SCANNER && s->overflow) {
        gate_log("WARN", "scanner_line", "gate=%s result=overlong", s->gate_id);
        s->used = 0;
        s->overflow = 0;
        return 0;
    }
    s->line[s->used] = '\0';
    if (s->spec.kind != DEVICE_SIM_SCANNER && s->used && s->line[s->used - 1] == '\r')
        s->line[--s->used] = '\0';
    int valid = !s->overflow;
    if (s->spec.kind == DEVICE_SIM_SCANNER) {
        if (s->used < 5 || memcmp(s->line, "SCAN ", 5) != 0) {
            gate_log("WARN", "scanner_line", "gate=%s result=unknown", s->gate_id);
            valid = 0;
        } else {
            for (size_t i = 0; i < s->used; ++i) {
                unsigned char ch = (unsigned char)s->line[i];
                if (ch == '\r' || ch == '\0' || ch > 127 || (i >= 5 && (ch <= 32 || ch >= 127))) {
                    gate_log("WARN", "scanner_line", "gate=%s result=invalid", s->gate_id);
                    valid = 0;
                    break;
                }
            }
            memmove(s->line, s->line + 5, s->used - 4);
            size_t length = s->used - 5;
            if (!valid || length > GATE_BARCODE_MAX || length + 1 > capacity)
                barcode[0] = '\0';
            else
                memcpy(barcode, s->line, length);
            if (valid && length <= GATE_BARCODE_MAX && length + 1 <= capacity)
                barcode[length] = '\0';
            s->used = 0;
            s->overflow = 0;
            return 1;
        }
    }
    size_t length = strlen(s->line);
    if (!valid || length > GATE_BARCODE_MAX || length + 1 > capacity)
        barcode[0] = '\0';
    else
        memcpy(barcode, s->line, length + 1);
    s->used = 0;
    s->overflow = 0;
    return valid || s->spec.kind != DEVICE_SIM_SCANNER ? 1 : 0;
}
void device_scanner_close(device_scanner *s) {
    if (s->fd >= 0 && s->fd != STDIN_FILENO)
        (void)close(s->fd);
    s->fd = -1;
}

static int output_send(device_outputs *o, const char *line) {
    if (o->spec.kind != DEVICE_SIM_OUTPUTS)
        return 0;
    if (o->fd < 0 && now_ms() >= o->retry_at_ms) {
        o->fd = sim_connect(&o->spec, o->gate_id, "outputs");
        if (o->fd < 0) {
            o->retry_at_ms = now_ms() + 1000;
            gate_log("WARN", "device_link", "gate=%s device=outputs state=disconnected",
                     o->gate_id);
        } else if (send_line(o->fd, o->net_led ? "LED NET ON\n" : "LED NET OFF\n") != 0) {
            close(o->fd);
            o->fd = -1;
            o->retry_at_ms = now_ms() + 1000;
            gate_log("WARN", "device_link", "gate=%s device=outputs state=disconnected",
                     o->gate_id);
        }
    }
    if (o->fd < 0)
        return 0;
    if (send_line(o->fd, line) == 0)
        return 0;
    close(o->fd);
    o->fd = -1;
    o->retry_at_ms = now_ms() + 1000;
    gate_log("WARN", "device_link", "gate=%s device=outputs state=disconnected", o->gate_id);
    return 0;
}
#ifdef HAVE_GPIOD
static int gpio_set(void *line, int value) { return gpiod_line_set_value(line, value); }
#endif
int device_outputs_open(device_outputs *o, const device_spec *spec, const char *gate_id) {
    *o = (device_outputs){.spec = *spec, .fd = -1};
    if (!gate_id || !*gate_id || strlen(gate_id) >= sizeof o->gate_id)
        return -1;
    for (const unsigned char *p = (const unsigned char *)gate_id; *p; ++p)
        if (*p <= 32 || *p >= 127)
            return -1;
    memcpy(o->gate_id, gate_id, strlen(gate_id) + 1);
    if (spec->kind == DEVICE_GPIO) {
#ifdef HAVE_GPIOD
        struct gpiod_chip *chip = gpiod_chip_open(spec->path);
        if (!chip)
            return -1;
        o->chip = chip;
        unsigned offsets[4] = {0, 1, 2, 3};
        const char *names[4] = {"GATEPOST_GPIO_GREEN", "GATEPOST_GPIO_RED", "GATEPOST_GPIO_RELAY",
                                "GATEPOST_GPIO_NET"};
        void **lines[4] = {&o->green, &o->red, &o->relay, &o->net};
        for (int i = 0; i < 4; ++i) {
            const char *value = getenv(names[i]);
            if (value) {
                char *end = NULL;
                unsigned long number = strtoul(value, &end, 10);
                if (!end || *end || number > UINT_MAX) {
                    device_outputs_close(o);
                    return -1;
                }
                offsets[i] = (unsigned)number;
            }
            *lines[i] = gpiod_chip_get_line(chip, offsets[i]);
            if (!*lines[i] || gpiod_line_request_output(*lines[i], "gatepost", 0) != 0) {
                device_outputs_close(o);
                return -1;
            }
        }
#else
        gate_log("ERROR", "device_open", "gate=%s device=gpio reason=unavailable", o->gate_id);
        return -1;
#endif
    }
    return 0;
}
int device_outputs_decide(device_outputs *o, int accepted, unsigned hold_ms) {
    if (o->spec.kind == DEVICE_STDOUT) {
        if (puts(accepted ? "ACCEPT" : "REJECT") == EOF || fflush(stdout) != 0)
            return -1;
        return 0;
    }
    if (o->spec.kind == DEVICE_SIM_OUTPUTS) {
        if (output_send(o, accepted ? "LIGHT GREEN\n" : "LIGHT RED\n") != 0)
            return -1;
        if (accepted) {
            char line[64];
            int n = snprintf(line, sizeof line, "RELAY OPEN %u\n", hold_ms);
            if (n < 0 || (size_t)n >= sizeof line || output_send(o, line) != 0)
                return -1;
        }
    }
#ifdef HAVE_GPIOD
    if (o->spec.kind == DEVICE_GPIO) {
        if (gpio_set(o->green, accepted) != 0 || gpio_set(o->red, !accepted) != 0 ||
            gpio_set(o->relay, accepted) != 0)
            return -1;
    }
#endif
    o->light_off_at_ms = now_ms() + (accepted ? hold_ms : 1000);
    return 0;
}
int device_outputs_network(device_outputs *o, int connected) {
    if (o->net_led == connected)
        return 0;
    o->net_led = connected;
#ifdef HAVE_GPIOD
    if (o->spec.kind == DEVICE_GPIO && gpio_set(o->net, connected) != 0)
        return -1;
#endif
    return output_send(o, connected ? "LED NET ON\n" : "LED NET OFF\n");
}
int device_outputs_tick(device_outputs *o) {
    if (o->spec.kind == DEVICE_SIM_OUTPUTS && o->fd < 0) {
        if (output_send(o, "") != 0)
            return -1;
    }
    if (o->light_off_at_ms && now_ms() >= o->light_off_at_ms) {
        o->light_off_at_ms = 0;
        if (output_send(o, "LIGHT OFF\n") != 0)
            return -1;
#ifdef HAVE_GPIOD
        if (o->spec.kind == DEVICE_GPIO &&
            (gpio_set(o->green, 0) != 0 || gpio_set(o->red, 0) != 0 || gpio_set(o->relay, 0) != 0))
            return -1;
#endif
    }
    if (o->spec.kind == DEVICE_SIM_OUTPUTS && o->fd >= 0) {
        char buffer[256];
        ssize_t n = recv(o->fd, buffer, sizeof buffer, MSG_DONTWAIT);
        if (n > 0) {
            for (ssize_t i = 0; i < n; ++i) {
                if (buffer[i] == '\n') {
                    o->incoming[o->incoming_used] = '\0';
                    if (!o->incoming_overflow && strcmp(o->incoming, "PASSED") == 0)
                        gate_log("INFO", "turnstile", "gate=%s action=passed", o->gate_id);
                    else
                        gate_log("WARN", "outputs_line", "gate=%s result=unknown", o->gate_id);
                    o->incoming_used = 0;
                    o->incoming_overflow = 0;
                } else if (o->incoming_used < 255)
                    o->incoming[o->incoming_used++] = buffer[i];
                else
                    o->incoming_overflow = 1;
            }
        } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
            close(o->fd);
            o->fd = -1;
            o->retry_at_ms = now_ms() + 1000;
            gate_log("WARN", "device_link", "gate=%s device=outputs state=disconnected",
                     o->gate_id);
        }
    }
    return 0;
}
void device_outputs_close(device_outputs *o) {
    if (o->fd >= 0)
        (void)close(o->fd);
    o->fd = -1;
#ifdef HAVE_GPIOD
    void *lines[4] = {o->green, o->red, o->relay, o->net};
    for (int i = 0; i < 4; ++i)
        if (lines[i])
            gpiod_line_release(lines[i]);
    if (o->chip)
        gpiod_chip_close(o->chip);
#endif
}
