#include <stdio.h>
#include <string.h>
#include "attendance.h"

static int valid_value(const char *value)
{
    return value &&
           !strchr(value, '|') &&
           !strchr(value, '\n') &&
           !strchr(value, '\r');
}

int save_attendance(
    const char *employee_id,
    const char *date,
    const char *check_in,
    const char *check_out,
    const char *status
)
{
    if (!valid_value(employee_id) ||
        !valid_value(date) ||
        !valid_value(check_in) ||
        !valid_value(check_out) ||
        !valid_value(status) ||
        employee_id[0] == '\0' ||
        date[0] == '\0' ||
        status[0] == '\0') {
        return 0;
    }

    if (strcmp(status, "Present") != 0 &&
        strcmp(status, "Absent") != 0 &&
        strcmp(status, "Leave") != 0) {
        return 0;
    }

    FILE *file = fopen("data/attendance.txt", "a+");

    if (!file) {
        perror("Unable to open attendance file");
        return 0;
    }

    rewind(file);

    char line[512];
    char existing_id[100];
    char existing_date[20];

    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%99[^|]|%19[^|]",
                   existing_id, existing_date) == 2) {

            if (strcmp(existing_id, employee_id) == 0 &&
                strcmp(existing_date, date) == 0) {
                fclose(file);
                return -1;
            }
        }
    }

    fprintf(file, "%s|%s|%s|%s|%s\n",
            employee_id, date, check_in, check_out, status);

    fclose(file);
    return 1;
}
