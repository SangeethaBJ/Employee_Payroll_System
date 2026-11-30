#ifndef PAYROLL_H
#define PAYROLL_H

int save_payroll(
    const char *employee_id,
    const char *month,
    double basic_salary,
    double allowances,
    double deductions,
    double net_salary,
    const char *payment_status
);

#endif
