#include "monitor.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_CONDS 2048 // Can be changed
#define MAX_NAME_LENGTH 256 // Can be changed

typedef struct {
    pthread_mutex_t mtx; // Monitor's internal mutex
    pthread_cond_t cond[MAX_CONDS]; // Monitor's internal conditions
    unsigned long long waiting[MAX_CONDS]; // // Monitor's internal counter for each condition
    unsigned long long num_conds; // Monitor's number of conditions
} monitor_shm;

struct monitor {
    monitor_shm *shm; // Monitor's core
    char name[MAX_NAME_LENGTH]; // Monitor's path name
};

monitor *monitor_create(const char *name, unsigned long long num_conds) {
    if(name == NULL || strlen(name) >= MAX_NAME_LENGTH || num_conds == 0 || num_conds > MAX_CONDS) { // Check if parameters are valid
        return NULL;
    }

    int fd = shm_open(name, O_CREAT | O_RDWR, 0600); // Try to open shared memory segment
    if(fd == -1) {
        perror("shm_open");
        return NULL;
    }

    if(ftruncate(fd, sizeof(monitor_shm)) == -1) { // Truncate the file specified by "fd" to sizeof(monitor_shm) bytes
        perror("ftruncate");
        close(fd);
        shm_unlink(name);
        return NULL;
    }

    monitor_shm *shm = mmap(NULL, sizeof(monitor_shm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); // Create shared memory object

    close(fd);
    if(shm == MAP_FAILED) {
        perror("mmap");
        shm_unlink(name);
        return NULL;
    }

    memset(shm, 0, sizeof(monitor_shm));

    pthread_mutexattr_t ma; // Initializing the mutex and it's attribute
    pthread_mutexattr_init(&ma);
    pthread_mutexattr_setpshared(&ma, PTHREAD_PROCESS_SHARED);
    int mc = pthread_mutex_init(&shm->mtx, &ma);
    pthread_mutexattr_destroy(&ma);
    if(mc != 0) {
        fprintf(stderr, "pthread_mutex_init: %s\n", strerror(mc));
        munmap(shm, sizeof(monitor_shm));
        shm_unlink(name);
        return NULL;
    }

    pthread_condattr_t ca; // Initializing the conditions and their attribute
    pthread_condattr_init(&ca);
    pthread_condattr_setpshared(&ca, PTHREAD_PROCESS_SHARED);

    for(unsigned long long i = 0; i < num_conds; ++i) {
        mc = pthread_cond_init(&shm->cond[i], &ca);
        if(mc != 0) {
            fprintf(stderr, "pthread_cond_init[%llu]: %s\n", i, strerror(mc));
            pthread_condattr_destroy(&ca);
            pthread_mutex_destroy(&shm->mtx);
            for(unsigned long long j = 0; j < i; ++j) pthread_cond_destroy(&shm->cond[j]);
            munmap(shm, sizeof(monitor_shm));
            shm_unlink(name);
            return NULL;
        }
    }
    pthread_condattr_destroy(&ca);

    monitor *m = malloc(sizeof(monitor)); // Bringing the object from memory into the current proccess
    if(m == NULL) {
        perror("malloc");
        pthread_mutex_destroy(&shm->mtx);
        for(unsigned long long j = 0; j < num_conds; ++j) pthread_cond_destroy(&shm->cond[j]);
        munmap(shm, sizeof(monitor_shm));
        shm_unlink(name);
        return NULL;
    }

    m->shm = shm;
    m->shm->num_conds = num_conds;
    strncpy(m->name, name, sizeof(m->name) - 1);
    m->name[sizeof(m->name) - 1] = '\0';

    return m;
}

monitor *monitor_open(const char *name) {
    if(name == NULL || strlen(name) >= MAX_NAME_LENGTH) { // Validating the parameter
        return NULL;
    }

    int fd = shm_open(name, O_RDWR, 0600); // Check if the path name is valid
    if(fd == -1) {
        perror("shm_open");
        return NULL;
    }

    monitor_shm *shm = mmap(NULL, sizeof(monitor_shm), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0); // Allocate memory for the object in the current proccess
    close(fd);
    if(shm == MAP_FAILED) {
        perror("mmap");
        return NULL;
    }

    if(shm->num_conds == 0 || shm->num_conds > MAX_CONDS) { // The function monitor_open can be called before monitor_create ends
        munmap(shm, sizeof(monitor_shm)); // therefore we prevent creating an invalid object
        return NULL;
    }

    monitor *m = malloc(sizeof(monitor)); // Allocate memory for the object
    if(m == NULL) {
        perror("malloc");
        munmap(shm, sizeof(monitor_shm));
        return NULL;
    }

    m->shm = shm;
    strncpy(m->name, name, sizeof(m->name) - 1);
    m->name[sizeof(m->name) - 1] = '\0';

    return m;
}

void monitor_close(monitor *m) {
    if(m == NULL) return;
    if(m->shm != NULL) munmap(m->shm, sizeof(monitor_shm)); // Freeing the memory occupied by the object
    free(m);
}

void monitor_enter(monitor *m) {
    if(m == NULL || m->shm == NULL) return; 
    pthread_mutex_lock(&m->shm->mtx); // Locks the mutex
}

void monitor_leave(monitor *m) {
    if(m == NULL || m->shm == NULL) return;
    pthread_mutex_unlock(&m->shm->mtx); // Unlocks the mutex
}

void monitor_wait(monitor *m, unsigned long long i) {
    if(m == NULL || m->shm == NULL || i >= m->shm->num_conds) return;
    m->shm->waiting[i]++; // Increments the number of threads/proccesses waiting on the specified conditon
    pthread_cond_wait(&m->shm->cond[i], &m->shm->mtx); // Puts thread/proccess to sleep
    if(m->shm->waiting[i] > 0) {
        m->shm->waiting[i]--; // Decrements the number of threads/proccess waiting on the specified conditon
    }
}

void monitor_signal(monitor *m, unsigned long long i) {
    if(m == NULL || m->shm == NULL || i >= m->shm->num_conds) return;
    if(m->shm->waiting[i] > 0) {
        pthread_cond_signal(&m->shm->cond[i]); // Wakes a thread/proccess waiting on this condition
    }
}

void monitor_broadcast(monitor *m, unsigned long long i) {
    if(m == NULL || m->shm == NULL || i >= m->shm->num_conds) return;
    if(m->shm->waiting[i] > 0) { // Wakes all threads/proccess waiting on this condition
        pthread_cond_broadcast(&m->shm->cond[i]);
    }
}

void monitor_destroy(monitor *m) { // Freeing the memory
    if(m == NULL) {
        return;
    }

    if(m->shm != NULL) {
        for(unsigned long long i = 0; i < m->shm->num_conds; ++i) {
            pthread_cond_destroy(&m->shm->cond[i]);
        }
        pthread_mutex_destroy(&m->shm->mtx);
        munmap(m->shm, sizeof(monitor_shm));
    }

    shm_unlink(m->name);
    free(m);
}

const char *monitor_name(monitor *m) { // Returns the monitor's path name
    if(m == NULL) {
        return NULL;
    }
    return m->name;
}

unsigned long long monitor_num_conds(monitor *m) { // Returns the monitor's number of conditions
    if(m == NULL) {
        return 0;
    }
    if(m->shm == NULL) {
        return 0;
    }
    return m->shm->num_conds;
}
