#ifndef MONITOR_H
#define MONITOR_H

typedef struct monitor monitor;

monitor *monitor_create(const char *name);
void monitor_destroy(monitor *m);

void monitor_enter(monitor *m);
void monitor_leave(monitor *m);

void monitor_wait(monitor *m);
void monitor_signal(monitor *m);
void monitor_broadcast(monitor *m);

#endif
