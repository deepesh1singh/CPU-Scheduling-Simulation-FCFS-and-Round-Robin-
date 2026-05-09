#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <limits.h>
#include <string.h>

#define MAX_PROCESSES 100
#define MAX_BURSTS 20

// Process States
typedef enum {
    NEW,            // Just created
    READY,          // Waiting in ready queue
    RUNNING,        // Currently executing
    BLOCKED,        // Waiting for I/O
    TERMINATED      // Completed execution
} ProcessState;

// Process Structure
typedef struct {
    int id;
    int arrival_time;
    int cpu_bursts[MAX_BURSTS];
    int io_bursts[MAX_BURSTS];
    int burst_count;
    
    ProcessState state;
    int current_burst_index;
    int burst_remaining;
    
    int total_cpu_time;
    int total_io_time;
    int wait_time;
    int turnaround_time;
    int start_time;
    int completion_time;
} Process;

// Event Types
typedef enum {
    PROCESS_ARRIVAL,
    CPU_BURST_COMPLETE,
    IO_BURST_COMPLETE,
    TIME_QUANTUM_EXPIRE
} EventType;

// Event Structure
typedef struct {
    int time;
    int process_id;
    EventType type;
} Event;

// Global Data Structures
Process processes[MAX_PROCESSES];
int num_processes = 0;

// Event Queue (Min Heap)
Event event_heap[MAX_PROCESSES * 10];
int event_heap_size = 0;

// Ready Queue (Circular Queue)
int ready_queue[MAX_PROCESSES];
int ready_front = 0;
int ready_rear = 0;
int ready_size = 0;

// Simulation Statistics
typedef struct {
    double avg_turnaround_time;
    double avg_waiting_time;
    int total_turnaround_time;
    int total_waiting_time;
    int cpu_idle_time;
    double cpu_utilization;
} SchedulerStats;

SchedulerStats scheduler_stats = {0};

// Verbose printing function
void verbose_print(int time, const char* message, int process_id) {
    #ifdef VERBOSE
    printf("%d\t: %s", time, message);
    if (process_id != -1) {
        printf(" Process %d", process_id);
    }
    printf("\n");
    #endif
}

// Event Heap Operations
void insert_event(Event event) {
    int i = event_heap_size++;
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (event.time >= event_heap[parent].time) break;
        
        event_heap[i] = event_heap[parent];
        i = parent;
    }
    event_heap[i] = event;
}

Event extract_min_event() {
    Event min_event = event_heap[0];
    event_heap[0] = event_heap[--event_heap_size];
    
    int i = 0;
    while (true) {
        int smallest = i;
        int left = 2 * i + 1;
        int right = 2 * i + 2;
        
        if (left < event_heap_size && event_heap[left].time < event_heap[smallest].time)
            smallest = left;
        
        if (right < event_heap_size && event_heap[right].time < event_heap[smallest].time)
            smallest = right;
        
        if (smallest == i) break;
        
        Event temp = event_heap[i];
        event_heap[i] = event_heap[smallest];
        event_heap[smallest] = temp;
        i = smallest;
    }
    
    return min_event;
}

// Ready Queue Operations
void enqueue_ready(int process_id) {
    if (ready_size < MAX_PROCESSES) {
        ready_queue[ready_rear] = process_id;
        ready_rear = (ready_rear + 1) % MAX_PROCESSES;
        ready_size++;
    }
}

int dequeue_ready() {
    if (ready_size > 0) {
        int process_id = ready_queue[ready_front];
        ready_front = (ready_front + 1) % MAX_PROCESSES;
        ready_size--;
        return process_id;
    }
    return -1;
}

// Input Reading
void read_input(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Error opening input file");
        exit(1);
    }
    
    fscanf(file, "%d", &num_processes);
    
    for (int i = 0; i < num_processes; i++) {
        Process *p = &processes[i];
        fscanf(file, "%d %d", &p->id, &p->arrival_time);
        
        p->state = NEW;
        p->current_burst_index = 0;
        p->burst_count = 0;
        p->wait_time = 0;
        p->turnaround_time = 0;
        p->total_cpu_time = 0;
        p->total_io_time = 0;
        p->start_time = -1;
        p->completion_time = -1;
        
        while (1) {
            int burst;
            fscanf(file, "%d", &burst);
            
            if (burst == -1) break;
            
            if (p->burst_count % 2 == 0) {
                p->cpu_bursts[p->burst_count/2] = burst;
                p->total_cpu_time += burst;
            } else {
                p->io_bursts[(p->burst_count-1)/2] = burst;
                p->total_io_time += burst;
            }
            p->burst_count++;
        }
        
        // Initial arrival event
        Event arrival = {
            p->arrival_time, 
            i, 
            PROCESS_ARRIVAL
        };
        insert_event(arrival);
    }
    
    fclose(file);
}

// Comparison function for sorting processes by completion time
int compare_completion_time(const void* a, const void* b) {
    Process* p1 = (Process*)a;
    Process* p2 = (Process*)b;
    return p1->completion_time - p2->completion_time;
}

// Round Robin Scheduling Simulation
void simulate_round_robin(int quantum) {
    // Reset simulation state
    memset(&scheduler_stats, 0, sizeof(SchedulerStats));
    event_heap_size = 0;
    ready_front = ready_rear = ready_size = 0;
    
    // Reload input and reset processes
    read_input("input.txt");
    
    int current_time = 0;
    bool cpu_busy = false;
    int running_process = -1;
    int total_execution_time = 0;
    
    #ifdef VERBOSE
    verbose_print(current_time, "Starting simulation", -1);
    #endif

    while (event_heap_size > 0) {
        Event event = extract_min_event();
        current_time = event.time;
        Process *p = &processes[event.process_id];

        switch (event.type) {
            case PROCESS_ARRIVAL:
                #ifdef VERBOSE
                verbose_print(current_time, "Process joins ready queue upon arrival", p->id);
                #endif
                p->state = READY;
                if (p->start_time == -1) {
                    p->start_time = current_time;
                    p->burst_remaining = p->cpu_bursts[0];
                }
                enqueue_ready(event.process_id);
                break;

            case CPU_BURST_COMPLETE:
                #ifdef VERBOSE
                verbose_print(current_time, "Process completes CPU burst", p->id);
                #endif
                cpu_busy = false;
                running_process = -1;
                
                if (p->current_burst_index >= p->burst_count - 1) {
                    // Process has completed all its bursts
                    p->state = TERMINATED;
                    p->completion_time = current_time;
                    p->turnaround_time = p->completion_time - p->start_time;
                    
                    #ifdef VERBOSE
                    verbose_print(current_time, "Process exits", p->id);
                    #endif
                } else {
                    // Process needs to do I/O
                    #ifdef VERBOSE
                    verbose_print(current_time, "Process enters IO", p->id);
                    #endif
                    p->state = BLOCKED;
                    p->current_burst_index++;
                    
                    // Schedule IO completion event
                    Event io_complete = {
                        current_time + p->io_bursts[p->current_burst_index/2],
                        event.process_id,
                        IO_BURST_COMPLETE
                    };
                    insert_event(io_complete);
                }
                
                #ifdef VERBOSE
                verbose_print(current_time, "CPU goes idle", -1);
                #endif
                break;

            case IO_BURST_COMPLETE:
                #ifdef VERBOSE
                verbose_print(current_time, "Process completes IO, joins ready queue", p->id);
                #endif
                p->state = READY;
                p->current_burst_index++;
                p->burst_remaining = p->cpu_bursts[p->current_burst_index/2];
                enqueue_ready(event.process_id);
                break;

            case TIME_QUANTUM_EXPIRE:
                #ifdef VERBOSE
                verbose_print(current_time, "Process joins ready queue after timeout", p->id);
                #endif
                if (p->state == RUNNING) {
                    p->state = READY;
                    cpu_busy = false;
                    running_process = -1;
                    enqueue_ready(event.process_id);
                }
                break;
        }

        // Schedule next process if CPU is free and ready queue is not empty
        if (!cpu_busy && ready_size > 0) {
            int next_pid = dequeue_ready();
            Process *next_p = &processes[next_pid];
            
            #ifdef VERBOSE
            verbose_print(current_time, "Process is scheduled to run", next_pid);
            #endif
            
            next_p->state = RUNNING;
            cpu_busy = true;
            running_process = next_pid;

            // Initialize wait time to 0


            // When scheduling a process:
            if (next_p->current_burst_index == 0) {
                // First burst: calculate wait time from arrival
                next_p->wait_time = current_time - next_p->arrival_time;
            }
            

            // Determine how long this process will run
            int time_needed = next_p->burst_remaining;
            int run_time = (time_needed <= quantum) ? time_needed : quantum;
            next_p->burst_remaining -= run_time;
            total_execution_time += run_time;

            // Schedule next event for this process
            Event next_event = {
                current_time + run_time,
                next_pid,
                (next_p->burst_remaining == 0) ? CPU_BURST_COMPLETE : TIME_QUANTUM_EXPIRE
            };
            insert_event(next_event);
        }

        // Track CPU idle time between events
        if (!cpu_busy && event_heap_size > 0) {
            Event next_event = event_heap[0];
            if (next_event.time > current_time) {
                scheduler_stats.cpu_idle_time += next_event.time - current_time;
                #ifdef VERBOSE
                verbose_print(current_time, "CPU goes idle", -1);
                #endif
            }
        }
    }

    // Compute total turnaround time and total waiting time
    int total_turnaround = 0;
    int total_wait = 0;
    for (int i = 0; i < num_processes; i++) {
        total_turnaround += processes[i].turnaround_time;
        total_wait += processes[i].wait_time;
    }

    // Calculate final statistics
    scheduler_stats.total_turnaround_time = current_time;
    scheduler_stats.total_waiting_time = total_wait;
    scheduler_stats.avg_turnaround_time = (double)total_turnaround / num_processes;
    scheduler_stats.avg_waiting_time = (double)total_wait / num_processes;
    scheduler_stats.cpu_utilization = 
        (total_execution_time * 100.0) / (total_execution_time + scheduler_stats.cpu_idle_time);
}

// Print Scheduling Statistics
void print_scheduling_stats(const char *scheduling_type, int quantum) {
    // Sort processes by completion time
    qsort(processes, num_processes, sizeof(Process), compare_completion_time);
    
    printf("\n**** %s", scheduling_type);
    if (quantum != INT_MAX) 
        printf(" (Quantum = %d)", quantum);
    printf(" ****\n");
    
    for (int i = 0; i < num_processes; i++) {
        Process *p = &processes[i];
        printf("%5d : Process %5d exits. Turnaround time = %4d (%3d%%), Wait time = %d\n", 
               p->completion_time, 
               p->id, 
               p->turnaround_time, 
               (p->turnaround_time * 100) / (p->total_cpu_time + p->total_io_time),
               p->wait_time);
    }
    
    printf("Average wait time = %.2f\n", scheduler_stats.avg_waiting_time);
    //printf("Average turnaround time = %.2f\n", scheduler_stats.avg_turnaround_time);
    printf("Total turnaround time = %d\n", scheduler_stats.total_turnaround_time);
    printf("CPU idle time = %d\n", scheduler_stats.cpu_idle_time);
    printf("CPU utilization = %.2f%%\n", scheduler_stats.cpu_utilization);
}

int main() {
    // Scheduling types with quantum values
    // FCFS Scheduling
    simulate_round_robin(INT_MAX);
    print_scheduling_stats("FCFS Scheduling", 0);

    // Round Robin with Quantum 10
    simulate_round_robin(10);
    print_scheduling_stats("RR Scheduling", 10);

    // Round Robin with Quantum 5
    simulate_round_robin(5);
    print_scheduling_stats("RR Scheduling", 5);
    
    return 0;
}