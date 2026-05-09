#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

#define MAX_BURSTS 20
#define MAX_PROCESSES 1000

// Structure to store process information
typedef struct {
    int id;
    int arrival_time;
    int cpu_bursts[MAX_BURSTS];
    int io_bursts[MAX_BURSTS];
    int num_cpu_bursts;
    int current_burst;
    int remaining_time;
    int start_time;
    int total_cpu_time;
    int total_io_time;
    int wait_time;    // Added to track wait time
    int state;  // 0: not started, 1: ready, 2: running, 3: waiting
} Process;

// Structure for queue nodes
typedef struct {
    int data[MAX_PROCESSES];
    int front, rear;
    int size;
} Queue;

// Global variables
Process processes[MAX_PROCESSES];
int n;  // Number of processes
int current_time;
int cpu_idle_time;
Queue ready_queue;
Queue event_queue;

// Queue operations remain the same as before
void init_queue(Queue *q) {
    q->front = q->rear = -1;
    q->size = 0;
}

int is_empty(Queue *q) {
    return q->size == 0;
}

void enqueue(Queue *q, int value) {
    if (q->size == MAX_PROCESSES) return;
    
    if (q->size == 0) {
        q->front = q->rear = 0;
    } else {
        q->rear = (q->rear + 1) % MAX_PROCESSES;
    }
    q->data[q->rear] = value;
    q->size++;
}

int dequeue(Queue *q) {
    if (is_empty(q)) return -1;
    
    int value = q->data[q->front];
    if (q->front == q->rear) {
        q->front = q->rear = -1;
    } else {
        q->front = (q->front + 1) % MAX_PROCESSES;
    }
    q->size--;
    return value;
}

int peek_event_queue() {
    if (event_queue.size == 0) return -1;
    return event_queue.data[0];
}

// Read input
void read_input() {
    FILE *fp = fopen("input.txt", "r");
    if (!fp) {
        printf("Error opening file proc.txt\n");
        exit(1);
    }

    if (fscanf(fp, "%d", &n) != 1) {
        printf("Error reading number of processes\n");
        fclose(fp);
        exit(1);
    }

    if (n > MAX_PROCESSES) {
        printf("Too many processes. Maximum allowed: %d\n", MAX_PROCESSES);
        fclose(fp);
        exit(1);
    }

    for (int i = 0; i < n; i++) {
        Process *p = &processes[i];
        int cpu_time;
        
        if (fscanf(fp, "%d %d", &p->id, &p->arrival_time) != 2) {
            printf("Error reading process %d details\n", i);
            fclose(fp);
            exit(1);
        }
        
        p->current_burst = 0;
        p->num_cpu_bursts = 0;
        p->total_cpu_time = 0;
        p->total_io_time = 0;
        p->state = 0;
        
        while (1) {
            if (fscanf(fp, "%d", &cpu_time) != 1) {
                printf("Error reading CPU burst for process %d\n", p->id);
                fclose(fp);
                exit(1);
            }
            
            p->cpu_bursts[p->num_cpu_bursts] = cpu_time;
            p->total_cpu_time += cpu_time;
            
            if (p->num_cpu_bursts >= MAX_BURSTS - 1) {
                printf("Too many bursts for process %d\n", p->id);
                fclose(fp);
                exit(1);
            }
            
            int io_time;
            if (fscanf(fp, "%d", &io_time) != 1) {
                printf("Error reading IO burst for process %d\n", p->id);
                fclose(fp);
                exit(1);
            }
            
            if (io_time == -1) {
                p->num_cpu_bursts++;
                break;
            }
            
            p->io_bursts[p->num_cpu_bursts] = io_time;
            p->total_io_time += io_time;
            p->num_cpu_bursts++;
        }
    }
    
    fclose(fp);
}

// Min-heap operations
void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

void heapify_down(int index) {
    int smallest = index;
    int left = 2 * index + 1;
    int right = 2 * index + 2;

    if (left < event_queue.size && 
        (processes[event_queue.data[left]].arrival_time < 
         processes[event_queue.data[smallest]].arrival_time ||
         (processes[event_queue.data[left]].arrival_time == 
          processes[event_queue.data[smallest]].arrival_time &&
          processes[event_queue.data[left]].id < 
          processes[event_queue.data[smallest]].id))) {
        smallest = left;
    }

    if (right < event_queue.size && 
        (processes[event_queue.data[right]].arrival_time < 
         processes[event_queue.data[smallest]].arrival_time ||
         (processes[event_queue.data[right]].arrival_time == 
          processes[event_queue.data[smallest]].arrival_time &&
          processes[event_queue.data[right]].id < 
          processes[event_queue.data[smallest]].id))) {
        smallest = right;
    }

    if (smallest != index) {
        swap(&event_queue.data[index], &event_queue.data[smallest]);
        heapify_down(smallest);
    }
}

void heapify_up(int index) {
    while (index > 0) {
        int parent = (index - 1) / 2;
        if (processes[event_queue.data[index]].arrival_time < 
            processes[event_queue.data[parent]].arrival_time ||
            (processes[event_queue.data[index]].arrival_time == 
             processes[event_queue.data[parent]].arrival_time &&
             processes[event_queue.data[index]].id < 
             processes[event_queue.data[parent]].id)) {
            swap(&event_queue.data[index], &event_queue.data[parent]);
            index = parent;
        } else {
            break;
        }
    }
}

void insert_event(int proc_index) {
    event_queue.data[event_queue.size] = proc_index;
    event_queue.size++;
    heapify_up(event_queue.size - 1);
}

int extract_min_event() {
    if (event_queue.size == 0) return -1;
    
    int min = event_queue.data[0];
    event_queue.size--;
    
    if (event_queue.size > 0) {
        event_queue.data[0] = event_queue.data[event_queue.size];
        heapify_down(0);
    }
    
    return min;
}

void schedule(int quantum) {
    // Initialize
    init_queue(&ready_queue);
    init_queue(&event_queue);
    current_time = 0;
    cpu_idle_time = 0;
    
    // Reset process states
    for (int i = 0; i < n; i++) {
        processes[i].state = 0;
        processes[i].current_burst = 0;
        processes[i].start_time = -1;
        processes[i].remaining_time = 0;
        insert_event(i);
    }

    printf("**** %s Scheduling%s%d ****\n", 
           quantum == INT_MAX ? "FCFS" : "RR",
           quantum == INT_MAX ? "" : " with q = ",
           quantum == INT_MAX ? 0 : quantum);

    #ifdef VERBOSE
    printf("0 : Starting\n");
    #endif

    // Main scheduling loop
    int running_process = -1;
    int next_quantum_end = -1;

    while (!is_empty(&event_queue) || !is_empty(&ready_queue) || running_process != -1) {
        // Handle all events at current_time
        while (!is_empty(&event_queue) && 
               processes[peek_event_queue()].arrival_time <= current_time) {
            int proc_index = extract_min_event();
            Process *p = &processes[proc_index];
            
            if (p->state == 0) {
                #ifdef VERBOSE
                printf("%d : Process %d joins ready queue upon arrival\n", 
                       current_time, p->id);
                #endif
                if (p->start_time == -1) p->start_time = current_time;
            } else if (p->state == 3) {  // Process finished IO
                #ifdef VERBOSE
                printf("%d : Process %d joins ready queue after IO completion\n", 
                       current_time, p->id);
                #endif
            }
            
            p->state = 1;  // Ready
            enqueue(&ready_queue, proc_index);
        }

        // Check if current process should be preempted
        if (running_process != -1 && current_time == next_quantum_end) {
            Process *p = &processes[running_process];
            if (p->remaining_time > 0) {
                #ifdef VERBOSE
                printf("%d : Process %d joins ready queue after timeout\n", 
                       current_time, p->id);
                #endif
                p->state = 1;
                enqueue(&ready_queue, running_process);
            }
            running_process = -1;
        }

        // Start new process if CPU is idle
        if (running_process == -1 && !is_empty(&ready_queue)) {
            running_process = dequeue(&ready_queue);
            Process *p = &processes[running_process];
            p->state = 2;  // Running

            if (p->remaining_time == 0) {
                p->remaining_time = p->cpu_bursts[p->current_burst];
            }
            
            int time_slice = quantum;
            if (time_slice > p->remaining_time) {
                time_slice = p->remaining_time;
            }
            next_quantum_end = current_time + time_slice;

            #ifdef VERBOSE
            printf("%d : Process %d is scheduled to run for time %d\n",
                   current_time, p->id, time_slice);
            #endif
        }

        // Move time forward
        if (running_process == -1) {
            if (!is_empty(&event_queue)) {
                int next_time = processes[peek_event_queue()].arrival_time;
                cpu_idle_time += next_time - current_time;
                current_time = next_time;
                #ifdef VERBOSE
                printf("%d : CPU goes idle\n", current_time);
                #endif
            } else {
                break;
            }
        } else {
            Process *p = &processes[running_process];
            int time_passed = next_quantum_end - current_time;
            current_time = next_quantum_end;
            p->remaining_time -= time_passed;

            if (p->remaining_time <= 0) {  // CPU burst complete
                p->current_burst++;
                
                if (p->current_burst == p->num_cpu_bursts) {  // Process complete
                    int turnaround = current_time - p->start_time;
                    int wait_time = turnaround - (p->total_cpu_time + p->total_io_time);
                    float percentage = (float)turnaround * 100 / 
                                    (p->total_cpu_time + p->total_io_time);
                    
                    printf("%d : Process %d exits. Turnaround time = %d (%d%%), Wait time = %d\n",
                           current_time, p->id, turnaround, (int)percentage, wait_time);
                    
                    #ifdef VERBOSE
                    printf("%d : CPU goes idle\n", current_time);
                    #endif
                } else {
                    p->state = 3;  // Waiting for IO
                    p->arrival_time = current_time + p->io_bursts[p->current_burst - 1];
                    insert_event(running_process);
                    
                    #ifdef VERBOSE
                    printf("%d : CPU goes idle\n", current_time);
                    #endif
                }
                running_process = -1;
                p->remaining_time = 0;
            }
        }
    }

    // Print statistics
    float total_wait_time = 0;
    for (int i = 0; i < n; i++) {
        Process *p = &processes[i];
        if (p->current_burst == p->num_cpu_bursts) {
            int turnaround = current_time - p->start_time;
            int wait_time = turnaround - (p->total_cpu_time + p->total_io_time);
            if (wait_time > 0) total_wait_time += wait_time;
        }
    }

    printf("Average wait time = %.2f\n", total_wait_time / n);
    printf("Total turnaround time = %d\n", current_time);
    printf("CPU idle time = %d\n", cpu_idle_time);
    float utilization = 100.0 * (current_time - cpu_idle_time) / current_time;
    printf("CPU utilization = %.2f%%\n\n", utilization);
}

int main() {
    read_input();
    schedule(INT_MAX);  // FCFS
    schedule(10);       // RR with q = 10
    schedule(5);        // RR with q = 5
    return 0;
}