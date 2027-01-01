# Monitor

Implementare in C a unui obiect de sincronizare tip **monitor** pentru procese si thread-uri, construit peste un mutex (`pthread_mutex_t`) si mai multe variabile conditionale (`pthread_cond_t`) cu `PTHREAD_PROCESS_SHARED`.

## Structura

- `monitor/monitor.h`, `monitor/monitor.c` : API-ul monitorului (`create`, `open`, `close`, `destroy`, `enter`, `leave`, `wait`, `signal`, `broadcast`, `name`, `num_conds`)
- `demos/demo1.c` : demo 1
- `demos/demo2.c` : demo 2

## Compilare și rulare

Din root:

**Demo 1**
```bash
gcc -Wall -Wextra demos/demo1.c monitor/monitor.c -Imonitor -o demo1 -pthread && ./demo1
```

**Demo 2**
```bash
gcc -Wall -Wextra demos/demo2.c monitor/monitor.c -Imonitor -o demo2 -pthread && ./demo2
```
