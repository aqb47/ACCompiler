#include "lexer.h"
#include <stdio.h>

// Get malloc'd buffer from file
static char* get_file_string(const char* path) {
    FILE* file = fopen(path, "rb");
    if (file == NULL) {
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    int size = ftell(file);

    rewind(file);

    char* buf = malloc(sizeof(char) * (size + 1));

    int read = fread(buf, 1, size, file);
    if (read != size) {
        free(buf);
        fclose(file);

        return NULL;
    }

    buf[size] = '\0';
    fclose(file);

    return buf;
}
