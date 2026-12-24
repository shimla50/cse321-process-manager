#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "pm.h"

pcb_t table[MAX_PROC];
int proc_count = 0, next_pid = 2, monitor_running = 1, monitor_ready = 0;
char action_message[256] = {0};
__thread int current_thread_id = -1;

pthread_mutex_t table_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t cond_wait = PTHREAD_COND_INITIALIZER;
pthread_cond_t cond_mon = PTHREAD_COND_INITIALIZER;
pthread_cond_t cond_mon_done = PTHREAD_COND_INITIALIZER;

int find_index(int pid) {
    for (int i = 0; i < proc_count; i++) if (table[i].pid == pid) return i;
    return -1;
}

void print_row(FILE *out, pcb_t p) {
    const char* states[] = {"RUNNING", "WAITING", "ZOMBIE", "TERMINATED"};
    if (p.state == TERMINATED) return;
    fprintf(out, "%d\t\t%d\t\t%s\t\t", p.pid, p.ppid, states[p.state]);
    if (p.state == ZOMBIE) fprintf(out, "%d\n", p.exit_status);
    else fprintf(out, "-\n");
}

void print_table(FILE *out) {
    fprintf(out, "PID\t\tPPID\t\tSTATE\t\tEXIT_STATUS\n");
    fprintf(out, "----------------------------------------------\n");
    for (int i = 0; i < proc_count; i++) print_row(out, table[i]);
    fprintf(out, "\n");
}

void* monitor_thread(void* arg) {
    (void)arg;
    FILE *fp = fopen("snapshots.txt", "w");
    if (fp) fclose(fp);

    pthread_mutex_lock(&table_lock);
    
    FILE *f = fopen("snapshots.txt", "a");
    if (f) {
        fprintf(f, "Initial Process Table\n");
        print_table(f);
        fclose(f);
    }
    
    monitor_ready = 1;
    pthread_cond_broadcast(&cond_mon_done);

    while (monitor_running) {
        pthread_cond_wait(&cond_mon, &table_lock);
        
        if (!monitor_running && action_message[0] == '\0') break;

        if (action_message[0] != '\0') {
            f = fopen("snapshots.txt", "a");
            if (f) {
                fprintf(f, "%s\n", action_message);
                print_table(f);
                fclose(f);
            }
            action_message[0] = '\0';
        }
        pthread_cond_broadcast(&cond_mon_done);
    }
    pthread_mutex_unlock(&table_lock);
    return NULL;
}

void pm_init() {
    pthread_mutex_lock(&table_lock);
    table[proc_count++] = (pcb_t){1, 0, RUNNING, -1};
    pthread_t mon;
    pthread_create(&mon, NULL, monitor_thread, NULL);
    pthread_detach(mon);
    
    while (!monitor_ready) {
        pthread_cond_wait(&cond_mon_done, &table_lock);
    }
    pthread_mutex_unlock(&table_lock);
}

int pm_fork(int p_pid) {
    pthread_mutex_lock(&table_lock);
    if (proc_count >= MAX_PROC || find_index(p_pid) == -1) {
        pthread_mutex_unlock(&table_lock); 
        return -1;
    }
    int new_pid = next_pid++;
    table[proc_count++] = (pcb_t){new_pid, p_pid, RUNNING, -1};
    
    sprintf(action_message, "Thread %d calls pm_fork %d", current_thread_id, p_pid);
    pthread_cond_signal(&cond_mon);
    pthread_cond_wait(&cond_mon_done, &table_lock);
    
    pthread_mutex_unlock(&table_lock);
    return new_pid;
}

void pm_exit(int pid, int status) {
    pthread_mutex_lock(&table_lock);
    int i = find_index(pid);
    if (i != -1) {
        table[i].state = ZOMBIE;
        table[i].exit_status = status;
        
        sprintf(action_message, "Thread %d calls pm_exit %d %d", current_thread_id, pid, status);
        pthread_cond_signal(&cond_mon);
        pthread_cond_wait(&cond_mon_done, &table_lock);
        
        pthread_cond_broadcast(&cond_wait);
    }
    pthread_mutex_unlock(&table_lock);
}

void pm_kill(int pid) { 
    pthread_mutex_lock(&table_lock);
    int i = find_index(pid);
    if (i != -1) {
        table[i].state = ZOMBIE;
        table[i].exit_status = -1;
        
        sprintf(action_message, "Thread %d calls pm_kill %d", current_thread_id, pid);
        pthread_cond_signal(&cond_mon);
        pthread_cond_wait(&cond_mon_done, &table_lock);
        
        pthread_cond_broadcast(&cond_wait);
    }
    pthread_mutex_unlock(&table_lock);
}

int pm_wait(int p_pid, int c_pid) {
    pthread_mutex_lock(&table_lock);
    int p_idx = find_index(p_pid);
    if (p_idx == -1) { pthread_mutex_unlock(&table_lock); return -1; }

    while (1) {
        int has_child = 0;
        int zombie_idx = -1;
        for (int i = 0; i < proc_count; i++) {
            if (table[i].ppid == p_pid && (c_pid == -1 || table[i].pid == c_pid)) {
                has_child = 1;
                if (table[i].state == ZOMBIE) {
                    zombie_idx = i;
                    break;
                }
            }
        }

        if (!has_child) {
            if (table[p_idx].state == WAITING) {
                table[p_idx].state = RUNNING;
            }
            pthread_mutex_unlock(&table_lock);
            return -1;
        }

        if (zombie_idx != -1) {
            int status = table[zombie_idx].exit_status;
            for (int i = zombie_idx; i < proc_count - 1; i++) {
                table[i] = table[i+1];
            }
            proc_count--;
            table[p_idx].state = RUNNING;
            
            sprintf(action_message, "Thread %d calls pm_wait %d %d", current_thread_id, p_pid, c_pid);
            pthread_cond_signal(&cond_mon);
            pthread_cond_wait(&cond_mon_done, &table_lock);
            
            pthread_mutex_unlock(&table_lock);
            return status;
        }

        if (table[p_idx].state != WAITING) {
            table[p_idx].state = WAITING;
        }
        
        pthread_cond_wait(&cond_wait, &table_lock);
    }
}

void pm_ps() {
    pthread_mutex_lock(&table_lock);
    printf("\n");
    print_table(stdout);
    pthread_mutex_unlock(&table_lock);
}

void execute_script(char* filename) {
    FILE* fp = fopen(filename, "r");
    if (!fp) return;
    char line[128];
    int a, b;
    while (fgets(line, sizeof(line), fp)) {
        if (sscanf(line, "fork %d", &a) == 1) pm_fork(a);
        else if (sscanf(line, "exit %d %d", &a, &b) == 2) pm_exit(a, b);
        else if (sscanf(line, "wait %d %d", &a, &b) == 2) pm_wait(a, b);
        else if (sscanf(line, "kill %d", &a) == 1) pm_kill(a);
        else if (sscanf(line, "sleep %d", &a) == 1) usleep(a * 1000);
    }
    fclose(fp);
}