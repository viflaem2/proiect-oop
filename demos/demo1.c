// Granat Andrei
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>
#include <sys/wait.h>
#include "monitor.h"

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
monitor *m = monitor_create("/monitor", 2);
if(m==NULL){
    printf("Eroare la crearea monitorului.\n");
    return 1;
}
int nr_procese=8;
int n=argc-1;
int *a=mmap(NULL,(n+2)*sizeof(int),PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
for(int i=0;i<n;i++)
	a[i]=atoi(argv[i+1]);
for(int proces=0;proces<nr_procese;proces++){
	if(fork()==0){
	    int etapa=0;
	    for(int lungime=1;lungime<n;lungime*=2){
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
		    monitor_signal(m, 0);
		    while(a[n+1] == etapa)
                monitor_wait(m, 1);
            etapa++;
		    monitor_leave(m);
		    }
		exit(0);
		}
	}
for(int lungime=1;lungime<n;lungime*=2){
    monitor_enter(m);
    while(a[n]<nr_procese)
		monitor_wait(m, 0);
    a[n]=0;
    a[n+1]++;
    monitor_broadcast(m, 1);
    monitor_leave(m);
}
for(int i=0;i<nr_procese;i++)
    wait(NULL);
for(int i=0;i<n;i++)
	printf("%d ",a[i]);
printf("\n");
munmap(a,(n+2)*sizeof(int));
monitor_destroy(m);
return 0;
}
