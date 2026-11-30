#ifndef ATTENDANCE_H
#define ATTENDANCE_H

int save_attendance(
    const char *employee_id,
    const char *date,
    const char *check_in,
    const char *check_out,
    const char *status
);

#endif
