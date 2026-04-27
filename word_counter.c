/*
 * A. Word Counter using fork() and pipe()
 *
 * The parent process creates one child process for each input file.
 * Each child counts the words in its assigned file and writes the result
 * to a pipe. If the file cannot be opened, the child sends -1.
 *
 * Compile:
 *   gcc -Wall -Wextra -std=c11 word_counter.c -o word_counter
 *
 * Run:
 *   ./word_counter file1.txt file2.txt missing.txt
 */

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAX_FILES 128
#define MAX_NAME_LENGTH 256

typedef struct {
    int index;
    int count;
} Result;

static int count_words_in_file(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (file == NULL) {
        return -1;
    }

    int word_count = 0;
    int in_word = 0;
    int ch;

    while ((ch = fgetc(file)) != EOF) {
        if (isspace((unsigned char)ch)) {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            word_count++;
        }
    }

    fclose(file);
    return word_count;
}

static int read_filenames_from_user(char filenames[MAX_FILES][MAX_NAME_LENGTH]) {
    int n;

    printf("How many files do you want to count? ");
    if (scanf("%d", &n) != 1 || n <= 0 || n > MAX_FILES) {
        fprintf(stderr, "Invalid number of files. Must be between 1 and %d.\n", MAX_FILES);
        return -1;
    }

    for (int i = 0; i < n; i++) {
        printf("Enter file %d path: ", i + 1);
        if (scanf("%255s", filenames[i]) != 1) {
            fprintf(stderr, "Could not read filename.\n");
            return -1;
        }
    }

    return n;
}

int main(int argc, char *argv[]) {
    char user_files[MAX_FILES][MAX_NAME_LENGTH];
    char *files_from_args[MAX_FILES];
    int file_count = 0;

    if (argc > 1) {
        file_count = argc - 1;
        if (file_count > MAX_FILES) {
            fprintf(stderr, "Too many files. Maximum is %d.\n", MAX_FILES);
            return EXIT_FAILURE;
        }
        for (int i = 0; i < file_count; i++) {
            files_from_args[i] = argv[i + 1];
        }
    } else {
        file_count = read_filenames_from_user(user_files);
        if (file_count <= 0) {
            return EXIT_FAILURE;
        }
        for (int i = 0; i < file_count; i++) {
            files_from_args[i] = user_files[i];
        }
    }

    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < file_count; i++) {
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");
            close(pipefd[0]);
            close(pipefd[1]);
            return EXIT_FAILURE;
        }

        if (pid == 0) {
            /* Child process: only writes to the pipe. */
            close(pipefd[0]);

            Result result;
            result.index = i;
            result.count = count_words_in_file(files_from_args[i]);

            if (write(pipefd[1], &result, sizeof(result)) != (ssize_t)sizeof(result)) {
                perror("child write");
                close(pipefd[1]);
                _exit(EXIT_FAILURE);
            }

            close(pipefd[1]);
            _exit(EXIT_SUCCESS);
        }
    }

    /* Parent process: only reads from the pipe. */
    close(pipefd[1]);

    int *counts = calloc((size_t)file_count, sizeof(int));
    if (counts == NULL) {
        perror("calloc");
        close(pipefd[0]);
        return EXIT_FAILURE;
    }

    for (int i = 0; i < file_count; i++) {
        Result result;
        ssize_t bytes_read = read(pipefd[0], &result, sizeof(result));

        if (bytes_read == (ssize_t)sizeof(result)) {
            counts[result.index] = result.count;
        } else {
            fprintf(stderr, "Parent could not read a complete result from pipe.\n");
        }
    }

    close(pipefd[0]);

    while (wait(NULL) > 0) {
        /* Wait for every child to prevent zombie processes. */
    }

    int total = 0;
    printf("\nWord count results:\n");
    printf("--------------------------------------------------\n");

    for (int i = 0; i < file_count; i++) {
        if (counts[i] == -1) {
            printf("%-30s : ERROR - file not found/openable\n", files_from_args[i]);
        } else {
            printf("%-30s : %d words\n", files_from_args[i], counts[i]);
            total += counts[i];
        }
    }

    printf("--------------------------------------------------\n");
    printf("Total words from readable files: %d\n", total);

    free(counts);
    return EXIT_SUCCESS;
}
