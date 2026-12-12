// Loads recorded plucks (raw ADC codes saved as text) for the host tests and the analyze tool.

#include "recording.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int recording_load(const char *path, recording_t *rec)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        return -1;
    }

    int capacity = 1 << 16;
    rec->raw = malloc(capacity * sizeof(int));
    rec->count = 0;

    char token[32];
    while (fscanf(f, "%31s", token) == 1) {
        char *end;
        long value = strtol(token, &end, 10);
        if (*end != '\0') {
            continue;  // not a number
        }
        if (rec->count == capacity) {
            capacity *= 2;
            rec->raw = realloc(rec->raw, capacity * sizeof(int));
        }
        rec->raw[rec->count++] = (int)value;
    }
    fclose(f);
    return 0;
}

void recording_free(recording_t *rec)
{
    free(rec->raw);
    rec->raw = NULL;
    rec->count = 0;
}

string_id_t recording_string_from_name(const char *path)
{
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    for (int s = 0; s < NUM_STRINGS; s++) {
        if (strncmp(name, NOTE_NAME[s], 2) == 0 && name[2] == '_') {
            return (string_id_t)s;
        }
    }
    return NUM_STRINGS;
}
