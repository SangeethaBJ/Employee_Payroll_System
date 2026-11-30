
#include <stdio.h>
#include <string.h>
#include "employee.h"

int save_employee(
    const char *employee_id,
    const char *name,
    const char *email,
    const char *department,
    double salary
)
{
    FILE *file = fopen("data/employees.txt", "r");

    if (file != NULL) {
        char line[1024];
        char existing_id[100];

        while (fgets(line, sizeof(line), file)) {
            if (sscanf(line, "%99[^|]", existing_id) == 1 &&
                strcmp(existing_id, employee_id) == 0) {
                fclose(file);
                return -1;
            }
        }

        fclose(file);
    }

    file = fopen("data/employees.txt", "a");

    if (file == NULL) {
        perror("Unable to open employee file");
        return 0;
    }

    fprintf(file, "%s|%s|%s|%s|%.2f\n",
            employee_id, name, email, department, salary);

    fclose(file);
    return 1;
}

int update_employee(
    const char *employee_id,
    const char *name,
    const char *email,
    const char *department,
    double salary
)
{
    FILE *file = fopen("data/employees.txt", "r");

    if (file == NULL)
        return 0;

    FILE *temp = fopen("data/employees.tmp", "w");

    if (temp == NULL) {
        fclose(file);
        return 0;
    }

    char line[1024];
    int found = 0;

    while (fgets(line, sizeof(line), file)) {
        char id[100];

        if (sscanf(line, "%99[^|]", id) == 1 &&
            strcmp(id, employee_id) == 0) {

            fprintf(temp, "%s|%s|%s|%s|%.2f\n",
                    employee_id, name, email, department, salary);

            found = 1;
        }
        else {
            fputs(line, temp);
        }
    }

    fclose(file);
    fclose(temp);

    if (!found) {
        remove("data/employees.tmp");
        return 0;
    }

    if (rename("data/employees.tmp", "data/employees.txt") != 0) {
        remove("data/employees.tmp");
        return 0;
    }

    return 1;
}

int delete_employee(const char *employee_id)
{
    FILE *file = fopen("data/employees.txt", "r");

    if (file == NULL)
        return 0;

    FILE *temp = fopen("data/employees.tmp", "w");

    if (temp == NULL) {
        fclose(file);
        return 0;
    }

    char line[1024];
    int found = 0;

    while (fgets(line, sizeof(line), file)) {
        char id[100];

        if (sscanf(line, "%99[^|]", id) == 1 &&
            strcmp(id, employee_id) == 0) {
            found = 1;
        }
        else {
            fputs(line, temp);
        }
    }

    fclose(file);
    fclose(temp);

    if (!found) {
        remove("data/employees.tmp");
        return 0;
    }

    if (rename("data/employees.tmp", "data/employees.txt") != 0) {
        remove("data/employees.tmp");
        return 0;
    }

    return 1;
}
