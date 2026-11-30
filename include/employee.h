#ifndef EMPLOYEE_H
#define EMPLOYEE_H

int save_employee(
    const char *employee_id,
    const char *name,
    const char *email,
    const char *department,
    double salary
);

int update_employee(
    const char *employee_id,
    const char *name,
    const char *email,
    const char *department,
    double salary
);

int delete_employee(const char *employee_id);

#endif
