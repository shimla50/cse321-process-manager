#ifndef PM_H
#define PM_H

#include <pthread.h>

#define MAX_PROC 64

typedef enum { RUNNING, WAITING, ZOMBIE, TERMINATED } state_t;

typedef struct {
    int pid;
    int ppid;
    state_t state;
    int exit_status;
} pcb_t;

extern pthread_mutex_t table_lock;
extern pthread_cond_t cond_wait;
extern pthread_cond_t cond_mon;
extern pthread_cond_t cond_mon_done;
extern int monitor_running;
extern int monitor_ready;
extern char action_message[256];
extern __thread int current_thread_id;

void pm_init();
int pm_fork(int parent_pid);
void pm_exit(int pid, int status);
int pm_wait(int parent_pid, int child_pid);
void pm_kill(int pid);
void pm_ps();
void execute_script(char* filename);

#endif