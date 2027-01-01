#ifndef MONITOR_H
#define MONITOR_H

typedef struct monitor monitor; // Monitor's struct

monitor *monitor_create(const char *name, unsigned long long num_conds); // Creates the monitor
void monitor_destroy(monitor *m); // Frees the monitor

monitor *monitor_open(const char *name); // Opens the monitor
void monitor_close(monitor *m); // Closes the monitor

void monitor_enter(monitor *m); // Calls the function that is responsable of locking the monitor's internal mutex
void monitor_leave(monitor *m); // Calls the function that is responsable of unlocking the monitor's internal mutex

void monitor_wait(monitor *m, unsigned long long i); // Waits on the specified condtion, also increments and decrements the number of threads waiting on it
void monitor_signal(monitor *m, unsigned long long i); // Signals a thread/proccess waiting on the specified condition
void monitor_broadcast(monitor *m, unsigned long long i); // Signals all threads/proccess waiting on the specified condition

const char *monitor_name(monitor *m); // Get monitor name
unsigned long long monitor_num_conds(monitor *m); // Get the monitor's number of total conditions

#endif
