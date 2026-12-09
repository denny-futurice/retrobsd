#include <stdarg.h>
#include <stdio.h>
#include <time.h>

#include "stdlib.h"
#include "unistd.h"

void usage()
{
    printf("Usage:\n");
    printf("idletest identifier max_count\n");
};

void write_log_message(const char *format, ...)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char timestamp_buffer[100];
    va_list args;

    strftime(timestamp_buffer, sizeof(timestamp_buffer), "%H:%M:%S", t);
    printf("%s : ", timestamp_buffer);
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
}

int main(int argc, char *argv[])
{
    if (argc < 3) {
        usage();
        return 1;
    };

    char *identifier = argv[1];
    int max_count = atoi(argv[2]);

    write_log_message("Starting idle tester %s", identifier);
    int counter = 0;
    while (counter < max_count) {
        counter++;
        write_log_message("idle %s", identifier);
        sleep(1);
    }
    return 0;
}
