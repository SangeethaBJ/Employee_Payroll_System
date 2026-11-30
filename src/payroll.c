#include <stdio.h>
#include <string.h>
#include "payroll.h"

static int valid_value(const char *value)
{
    return value &&
           !strchr(value, '|') &&
           !strchr(value, '\n') &&
           !strchr(value, '\r');
}

int save_payroll(
    const char *employee_id,
    const char *month,
    double basic_salary,
    double allowances,
    double deductions,
    double net_salary,
    const char *payment_status
)
{
    if (!valid_value(employee_id) ||
        !valid_value(month) ||
        !valid_value(payment_status) ||
        employee_id[0] == '\0' ||
        month[0] == '\0') {
        return 0;
    }

    if (strcmp(payment_status, "Paid") != 0 &&
        strcmp(payment_status, "Pending") != 0) {
        return 0;
    }

    if (basic_salary < 0 || allowances < 0 ||
        deductions < 0 || net_salary < 0 ||
        net_salary != basic_salary + allowances - deductions) {
        return 0;
    }

    FILE *file = fopen("data/payroll.txt", "a+");

    if (file == NULL) {
        perror("Unable to open payroll file");
        return 0;
    }

    rewind(file);

    char line[512];
    char existing_id[100];
    char existing_month[30];

    while (fgets(line, sizeof(line), file)) {
        if (sscanf(line, "%99[^|]|%29[^|]",
                   existing_id, existing_month) == 2) {

            if (strcmp(existing_id, employee_id) == 0 &&
                strcmp(existing_month, month) == 0) {
                fclose(file);
                return -1;
            }
        }
    }

    fprintf(file, "%s|%s|%.2f|%.2f|%.2f|%.2f|%s\n",
            employee_id,
            month,
            basic_salary,
            allowances,
            deductions,
            net_salary,
            payment_status);

    fclose(file);

    return 1;
}
