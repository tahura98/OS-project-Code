/*
 * C. Parallel Matrix Adder using POSIX threads
 *
 * Each thread receives a unique range of matrix rows. It reads from A and B
 * and writes to C. Because no two threads write to the same row, no mutex is
 * required.
 *
 * Compile:
 *   gcc -O2 -Wall -Wextra -std=c11 matrix_add.c -o matrix_add -pthread
 *
 * Run:
 *   ./matrix_add 4 1200 1200
 */

#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

typedef struct {
    int thread_id;
    int start_row;
    int end_row; /* exclusive */
    int rows;
    int cols;
    const int *A;
    const int *B;
    int *C;
} ThreadData;

static double seconds_between(struct timespec start, struct timespec end) {
    double sec = (double)(end.tv_sec - start.tv_sec);
    double nsec = (double)(end.tv_nsec - start.tv_nsec) / 1000000000.0;
    return sec + nsec;
}

static void *add_rows(void *arg) {
    ThreadData *data = (ThreadData *)arg;

    for (int r = data->start_row; r < data->end_row; r++) {
        for (int c = 0; c < data->cols; c++) {
            int index = r * data->cols + c;
            data->C[index] = data->A[index] + data->B[index];
        }
    }

    printf("Thread %d handled rows %d to %d\n",
           data->thread_id,
           data->start_row,
           data->end_row - 1);

    return NULL;
}

static void fill_matrices(int *A, int *B, int rows, int cols) {
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int index = r * cols + c;
            A[index] = (r + c) % 100;
            B[index] = (r * 2 + c * 3) % 100;
        }
    }
}

static int verify_result(const int *A, const int *B, const int *C, int rows, int cols) {
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int index = r * cols + c;
            if (C[index] != A[index] + B[index]) {
                fprintf(stderr, "Verification failed at row %d column %d\n", r, c);
                return 0;
            }
        }
    }
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <threads> [rows] [cols]\n", argv[0]);
        fprintf(stderr, "Example: %s 4 1200 1200\n", argv[0]);
        return EXIT_FAILURE;
    }

    int thread_count = atoi(argv[1]);
    int rows = (argc >= 3) ? atoi(argv[2]) : 1000;
    int cols = (argc >= 4) ? atoi(argv[3]) : 1000;

    if (thread_count <= 0 || rows <= 0 || cols <= 0) {
        fprintf(stderr, "Threads, rows, and columns must be positive integers.\n");
        return EXIT_FAILURE;
    }

    if (thread_count > rows) {
        printf("Thread count is greater than row count. Reducing threads to %d.\n", rows);
        thread_count = rows;
    }

    size_t total_cells = (size_t)rows * (size_t)cols;
    int *A = malloc(total_cells * sizeof(int));
    int *B = malloc(total_cells * sizeof(int));
    int *C = malloc(total_cells * sizeof(int));

    if (A == NULL || B == NULL || C == NULL) {
        perror("malloc");
        free(A);
        free(B);
        free(C);
        return EXIT_FAILURE;
    }

    fill_matrices(A, B, rows, cols);

    pthread_t *threads = malloc((size_t)thread_count * sizeof(pthread_t));
    ThreadData *thread_data = malloc((size_t)thread_count * sizeof(ThreadData));

    if (threads == NULL || thread_data == NULL) {
        perror("malloc");
        free(A);
        free(B);
        free(C);
        free(threads);
        free(thread_data);
        return EXIT_FAILURE;
    }

    struct timespec start_time;
    struct timespec end_time;
    clock_gettime(CLOCK_MONOTONIC, &start_time);

    int base_rows = rows / thread_count;
    int remainder = rows % thread_count;
    int next_start = 0;

    for (int i = 0; i < thread_count; i++) {
        int rows_for_this_thread = base_rows + (i < remainder ? 1 : 0);

        thread_data[i].thread_id = i;
        thread_data[i].start_row = next_start;
        thread_data[i].end_row = next_start + rows_for_this_thread;
        thread_data[i].rows = rows;
        thread_data[i].cols = cols;
        thread_data[i].A = A;
        thread_data[i].B = B;
        thread_data[i].C = C;

        if (pthread_create(&threads[i], NULL, add_rows, &thread_data[i]) != 0) {
            perror("pthread_create");
            free(A);
            free(B);
            free(C);
            free(threads);
            free(thread_data);
            return EXIT_FAILURE;
        }

        next_start += rows_for_this_thread;
    }

    for (int i = 0; i < thread_count; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            perror("pthread_join");
            free(A);
            free(B);
            free(C);
            free(threads);
            free(thread_data);
            return EXIT_FAILURE;
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &end_time);

    printf("\nMatrix size: %d x %d\n", rows, cols);
    printf("Threads used: %d\n", thread_count);
    printf("Elapsed time: %.6f seconds\n", seconds_between(start_time, end_time));
    printf("Sample check: C[0][0] = %d + %d = %d\n", A[0], B[0], C[0]);

    if (verify_result(A, B, C, rows, cols)) {
        printf("Verification: SUCCESS\n");
    } else {
        printf("Verification: FAILED\n");
    }

    free(A);
    free(B);
    free(C);
    free(threads);
    free(thread_data);
    return EXIT_SUCCESS;
}
