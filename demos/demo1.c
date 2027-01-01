// Granat Andrei

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct monitor{
	pthread_mutex_t mtx;
	pthread_cond_t cond;
} monitor;

monitor* monitor_create(){
	int fd=shm_open("/monitor",O_CREAT|O_RDWR,0600);
	ftruncate(fd,sizeof(monitor));
	monitor *m=mmap(NULL,sizeof(monitor),PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);
	close(fd);

	pthread_mutexattr_t ma;
	pthread_mutexattr_init(&ma);
	pthread_mutexattr_setpshared(&ma,PTHREAD_PROCESS_SHARED);
	pthread_mutex_init(&m->mtx,&ma);
	pthread_mutexattr_destroy(&ma);

	pthread_condattr_t ca;
	pthread_condattr_init(&ca);
	pthread_condattr_setpshared(&ca,PTHREAD_PROCESS_SHARED);
	pthread_cond_init(&m->cond,&ca);
	pthread_condattr_destroy(&ca);

	return m;
}

void monitor_enter(monitor *m){
    pthread_mutex_lock(&m->mtx);
}

void monitor_leave(monitor *m){
    pthread_mutex_unlock(&m->mtx);
}

void monitor_wait(monitor *m){
    pthread_cond_wait(&m->cond,&m->mtx);
}

void monitor_signal(monitor *m){
    pthread_cond_signal(&m->cond);
}

void monitor_broadcast(monitor *m){
    pthread_cond_broadcast(&m->cond);
}

void monitor_destroy(monitor *m){
	pthread_mutex_destroy(&m->mtx);
	pthread_cond_destroy(&m->cond);
	munmap(m,sizeof(monitor));
	shm_unlink("/monitor");
}

void merge(int *src, int *dst, int left, int mid, int right) {
    int i = left, j = mid, k = left;
    while (i < mid && j < right){
        if (src[i] <= src[j])
            dst[k++] = src[i++];
        else
            dst[k++] = src[j++];
    }
    while (i < mid)
        dst[k++] = src[i++];

    while (j < right)
        dst[k++] = src[j++];
}


int main(int argc,char *argv[]){
monitor *m=monitor_create();
int nr_procese=8;
int n=argc-1;
int *a=mmap(NULL,(n+1)*sizeof(int),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
for(int i=0;i<n;i++)
	a[i]=atoi(argv[i+1]);
for(int lungime=1;lungime<n;lungime*=2){
	a[n]=0;
	for(int proces=0;proces<nr_procese;proces++){
		if(fork()!=0)
			continue;
	    int aux[n];
	    for(int left=proces*2*lungime;left<n;left+=nr_procese*2*lungime){
			int mid=left+lungime;
			if(mid>n)
				mid=n;
			int right=left+2*lungime;
			if(right>n)
				right=n;
			merge(a,aux,left,mid,right);
			for(int i=left;i<right;i++)
				a[i]=aux[i];
			}
		monitor_enter(m);
		a[n]++;
		monitor_signal(m);
		monitor_leave(m);
		exit(0);
		}
	monitor_enter(m);
	while(a[n]<nr_procese)
		monitor_wait(m);
	monitor_leave(m);
	}
for(int i=0;i<n;i++)
	printf("%d ",a[i]);
printf("\n");
munmap(a,(n+1)*sizeof(int));
monitor_destroy(m);
return 0;
}
