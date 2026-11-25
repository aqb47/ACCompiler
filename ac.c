#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char* argv[]) {
    // 'path/to/src.c'
    int file_path_length = strlen(argv[1]);

    char source_folder_path[file_path_length];
    strcpy(source_folder_path, argv[1]);
    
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
    
    printf("%s\n%s\n", source_folder_path, source_file_name);

    return 0;
}