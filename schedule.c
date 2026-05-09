#include <stdio.h>
#include <stdlib.h>
#include <limits.h>

#define MAX_PROCESSES 100
#define MAX_BURSTS 100
#define INF 1e9

// Structure to store process information
typedef struct {
    int id;
    int arrival_time;
    int num_bursts;
    int burst_times[MAX_BURSTS];
    int current_burst;
    int state; // 0: not arrived, 1: ready, 2: running, 3: blocked, 4: finished
    int start_time;
    int end_time;
    int wait_time;
    int turnaround_time;
} Process;

// Structure for the event queue (min-heap)
typedef struct {
    int time;
    int process_index;
    int event_type; // 0: arrival, 1: CPU end, 2: IO end, 3: timeout
} Event;

// Global variables
Process processes[MAX_PROCESSES];
int num_processes;
int current_time = 0;
int cpu_idle_time = 0;
int cpu_busy_time = 0;

// Min-heap implementation for the event queue
Event event_queue[MAX_PROCESSES * MAX_BURSTS];
int event_count = 0;

void swap_events(int i, int j) {
    Event temp = event_queue[i];
    event_queue[i] = event_queue[j];
    event_queue[j] = temp;
}

void heapify_up(int index) {
    while (index > 0 && event_queue[(index - 1) / 2].time > event_queue[index].time) {
        swap_events(index, (index - 1) / 2);
        index = (index - 1) / 2;
    }
}

void heapify_down(int index) {
    int smallest = index;
    int left = 2 * index + 1;
    int right = 2 * index + 2;

    if (left < event_count && event_queue[left].time < event_queue[smallest].time)
        smallest = left;
    if (right < event_count && event_queue[right].time < event_queue[smallest].time)
        smallest = right;

    if (smallest != index) {
        swap_events(index, smallest);
        heapify_down(smallest);
    }
}

void push_event(int time, int process_index, int event_type) {
    event_queue[event_count].time = time;
    event_queue[event_count].process_index = process_index;
    event_queue[event_count].event_type = event_type;
    heapify_up(event_count);
    event_count++;
}

Event pop_event() {
    Event event = event_queue[0];
    event_count--;
    event_queue[0] = event_queue[event_count];
    heapify_down(0);
    return event;
}

// Function to read the input file
void read_input_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Error opening file");
        exit(1);
    }

    fscanf(file, "%d", &num_processes);
    for (int i = 0; i < num_processes; i++) {
        fscanf(file, "%d %d", &processes[i].id, &processes[i].arrival_time);
        processes[i].num_bursts = 0;
        processes[i].current_burst = 0;
        processes[i].state = 0;
        processes[i].wait_time = 0;
        processes[i].turnaround_time = 0;

        int burst_time;
        while (fscanf(file, "%d", &burst_time) == 1 && burst_time != -1) {
            processes[i].burst_times[processes[i].num_bursts++] = burst_time;
        }
    }

    fclose(file);
}

// Function to simulate scheduling
void schedule(int quantum) {
    // Initialize event queue with arrival events
    for (int i = 0; i < num_processes; i++) {
        push_event(processes[i].arrival_time, i, 0);
    }

    int cpu_free = 1;
    int running_process = -1;
    int remaining_time = 0;

    while (event_count > 0) {
        Event event = pop_event();
        current_time = event.time;
        int process_index = event.process_index;
        Process *process = &processes[process_index];

        switch (event.event_type) {
            case 0: // Arrival
                process->state = 1;
                push_event(current_time, process_index, 0);
                break;

            case 1: // CPU burst end
                process->current_burst++;
                if (process->current_burst >= process->num_bursts) {
                    process->state = 4;
                    process->end_time = current_time;
                    process->turnaround_time = process->end_time - process->arrival_time;
                    process->wait_time = process->turnaround_time;
                    for (int i = 0; i < process->num_bursts; i++) {
                        process->wait_time -= process->burst_times[i];
                    }
                    printf("%d : Process %d exits. Turnaround time = %d (%d%%), Wait time = %d\n",
                           current_time, process->id, process->turnaround_time,
                           (process->turnaround_time * 100) / (process->end_time - process->arrival_time),
                           process->wait_time);
                } else {
                    process->state = 3;
                    push_event(current_time + process->burst_times[process->current_burst], process_index, 2);
                }
                cpu_free = 1;
                break;

            case 2: // IO burst end
                process->state = 1;
                push_event(current_time, process_index, 0);
                break;

            case 3: // Timeout
                process->state = 1;
                push_event(current_time, process_index, 0);
                cpu_free = 1;
                break;
        }

        // Schedule the next process if CPU is free
        if (cpu_free) {
            for (int i = 0; i < num_processes; i++) {
                if (processes[i].state == 1) {
                    running_process = i;
                    processes[i].state = 2;
                    int burst_time = processes[i].burst_times[processes[i].current_burst];
                    int run_time = (quantum == INF) ? burst_time : (burst_time < quantum ? burst_time : quantum);
                    push_event(current_time + run_time, i, (run_time < burst_time) ? 3 : 1);
                    cpu_free = 0;
                    break;
                }
            }
            if (cpu_free) {
                cpu_idle_time++;
            } else {
                cpu_busy_time++;
            }
        }
    }
}

// Main function
int main() {
    read_input_file("input.txt");

    printf("**** FCFS Scheduling ****\n");
    schedule(INF);

    printf("\n**** RR Scheduling with q = 10 ****\n");
    schedule(10);

    printf("\n**** RR Scheduling with q = 5 ****\n");
    schedule(5);

    // Calculate and print aggregate performance figures
    int total_turnaround_time = current_time;
    int total_wait_time = 0;
    for (int i = 0; i < num_processes; i++) {
        total_wait_time += processes[i].wait_time;
    }
    float avg_wait_time = (float)total_wait_time / num_processes;
    float cpu_utilization = (float)cpu_busy_time / (cpu_busy_time + cpu_idle_time) * 100;

    printf("\nAverage wait time = %.2f\n", avg_wait_time);
    printf("Total turnaround time = %d\n", total_turnaround_time);
    printf("CPU idle time = %d\n", cpu_idle_time);
    printf("CPU utilization = %.2f%%\n", cpu_utilization);

    return 0;
}