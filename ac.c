#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <unistd.h>
#include <sys/wait.h>

int run(char* command[]) {
    // Create new child process
    pid_t pid = fork();

    // If fork() fails
    if (pid == -1) {
        _exit(EXIT_FAILURE);
    }
    else if (pid == 0) {
        execvp(command[0], command);

        // This will only run if execvp() fails
        _exit(EXIT_FAILURE);
    }
    else {
        int status;

        // Wait for child process to finish
        if (waitpid(pid, &status, 0) == -1) {
            _exit(EXIT_FAILURE);
        }

        // Return code of preprocessing stage
       return WIFEXITED(status);
    }

    return -1;
}

int main(int argc, char* argv[]) {
    // 'path/to/src.c'
    int file_path_length = strlen(argv[1]);

    // 'path/to/'
    char source_folder_path[file_path_length];
    strcpy(source_folder_path, argv[1]);
    
    // 'src.c'
    char source_file_name[file_path_length];

    // Separate 'path/to/src.c' to 'path/to' and 'src'
    for (int i = file_path_length; i >= 0; i--) {
        // Right to left, last slash is after folder path. What is to the right is the file name
        if (source_folder_path[i] == '/') {
            for (int j = i + 1; j <= file_path_length; j++) source_file_name[j - i - 1] = source_folder_path[j];

            source_folder_path[i] = '\0';
            break;
        }
    }

    // Run 'gcc -E -P <path> -o <preprocess_path>'

    // Preprocess path is just the normal source path with '.i' extension
    char preprocess_path[file_path_length];
    strcpy(preprocess_path, argv[1]);
    for (int i = file_path_length; i >= 0; i--) {
        if (preprocess_path[i] == 'c') { 
            preprocess_path[i] = 'i';
            break;
        }
    }

    // Build the command
    char* preprocess_command[] = {"gcc", "-E", "-P", argv[1], "-o", preprocess_path, NULL};

    int preprocess_exit_code = run(preprocess_command);

    // Check if preprocessing went correctly
    if (preprocess_exit_code != 0) return 1;

    return 0;
}