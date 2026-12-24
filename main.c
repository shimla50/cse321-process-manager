#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include "pm.h"

typedef struct {
    int id;
    char* filename;
} thread_arg_t;

void* worker(void* arg) {
    thread_arg_t* t = (thread_arg_t*)arg;
    current_thread_id = t->id;
    execute_script(t->filename);
    free(t);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: ./pm_sim thread0.txt thread1.txt ...\n");
        return 1;
    }

    pm_init();

    int n = argc - 1;
    pthread_t* threads = malloc(n * sizeof(pthread_t));

    for (int i = 0; i < n; i++) {
        thread_arg_t* arg = malloc(sizeof(thread_arg_t));
        arg->id = i;
        arg->filename = argv[i + 1];
        pthread_create(&threads[i], NULL, worker, arg);
    }

    for (int i = 0; i < n; i++) {
        pthread_join(threads[i], NULL);
    }

    usleep(100000); 
    
    pthread_mutex_lock(&table_lock);
    monitor_running = 0;
    pthread_cond_signal(&cond_mon);
    pthread_mutex_unlock(&table_lock);

    printf("Simulation complete.");
    pm_ps();
    
    free(threads);
    return 0;
}