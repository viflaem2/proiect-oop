#include "monitor.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    pthread_mutex_t mtx;
    pthread_cond_t cond;
} monitor_shm;

struct monitor {
    monitor_shm *shm;
    char name[256];
};

monitor *monitor_create(const char *name) {
    if (name == NULL || strlen(name) >= 256) {
        return NULL;
    }

    int fd = shm_open(name, O_CREAT | O_RDWR, 0600);
    if (fd == -1) {
        perror("shm_open");
        return NULL;
    }

    if (ftruncate(fd, sizeof(monitor_shm)) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink(name);
        return NULL;
    }

    monitor_shm *shm = mmap(NULL, sizeof(monitor_shm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

    close(fd);
    if (shm == MAP_FAILED) {
        perror("mmap");
        shm_unlink(name);
        return NULL;
    }

    memset(shm, 0, sizeof(monitor_shm));

    pthread_mutexattr_t ma;
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_SHARED);
    int mc = pthread_mutex_init(&shm->mtx, &ma);
    pthread_mutexattr_destroy(&ma);
    if (mc != 0) {
        fprintf(stderr, "pthread_mutex_init: %s\n", strerror(mc));
        munmap(shm, sizeof(monitor_shm));
        shm_unlink(name);
        return NULL;
    }

    pthread_condattr_t ca;
    pthread_condattr_init(&ca);
    pthread_condattr_setpshared(&ca, PTHREAD_PROCESS_SHARED);
    mc = pthread_cond_init(&shm->cond, &ca);
    pthread_condattr_destroy(&ca);
    if (mc != 0) {
        fprintf(stderr, "pthread_cond_init: %s\n", strerror(mc));
        pthread_mutex_destroy(&shm->mtx);
        munmap(shm, sizeof(monitor_shm));
        shm_unlink(name);
        return NULL;
    }

    monitor *m = malloc(sizeof(monitor));
    if (m == NULL) {
        perror("malloc");
        pthread_cond_destroy(&shm->cond);
        pthread_mutex_destroy(&shm->mtx);
        munmap(shm, sizeof(monitor_shm));
        shm_unlink(name);
        return NULL;
    }

    m->shm = shm;
    strncpy(m->name, name, sizeof(m->name) - 1);
	m->name[sizeof(m->name) - 1] = '\0';
	
    return m;
}

void monitor_enter(monitor *m) {
    if (m == NULL || m->shm == NULL) return;
    pthread_mutex_lock(&m->shm->mtx);
}

void monitor_leave(monitor *m) {
    if (m == NULL || m->shm == NULL) return;
    pthread_mutex_unlock(&m->shm->mtx);
}

void monitor_wait(monitor *m) {
    if (m == NULL || m->shm == NULL) return;
    pthread_cond_wait(&m->shm->cond, &m->shm->mtx);
}

void monitor_signal(monitor *m) {
    if (m == NULL || m->shm == NULL) return;
    pthread_cond_signal(&m->shm->cond);
}

void monitor_broadcast(monitor *m) {
    if (m == NULL || m->shm == NULL) return;
    pthread_cond_broadcast(&m->shm->cond);
}

void monitor_destroy(monitor *m) {
    if (m == NULL) {
        return;
    }

    if (m->shm != NULL) {
        pthread_cond_destroy(&m->shm->cond);
        pthread_mutex_destroy(&m->shm->mtx);
        munmap(m->shm, sizeof(monitor_shm));
    }

    shm_unlink(m->name);
    free(m);
}
